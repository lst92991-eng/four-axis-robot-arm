"""Field I/O for the existing C++ game, with physical USB-CAN and RV1106."""

import base64
import ctypes
from http.client import HTTPConnection
import json
import os
from pathlib import Path
import queue
import select
import shlex
import signal
import socket
import subprocess
import sys
import threading
import time
import tomllib
import zlib

from drive import Drive, PROFILE, ROOT, SET_SPEED_GAINS

BENCH = Path(__file__).resolve().parent
ADB = os.environ.get('SCARA_ADB', 'adb')
ADB_TARGET = ['-s', os.environ['ANDROID_SERIAL']] if os.environ.get('ANDROID_SERIAL') else []
MODEL = '/userdata/scara-yolo-v3/xiangqi14-local-v3-rv1106.rknn'
MODEL_SHA = 'ce9c91f4668cb0ec58f836432546b7eb2aebfc675ba696ce9788968560dcbdd2'
NPU_PORT = 18188

# ---------板端设备准备区---------
# ADB 先确认 NPU 设备节点，随后用独占连接控制电磁铁。
BOARD_BOOTSTRAP = '''
set -e
test -c /dev/rknpu || insmod /oem/usr/ko/rknpu.ko
test -c /dev/rknpu
echo SCARA_IO_READY
'''

# 这段程序在 RV1106 上运行。hold 将吸合 GPIO 拉高，off 将两路控制清零，退出也会关断。
BRIDGE_SCRIPT = f'''
from fcntl import flock, LOCK_EX, LOCK_NB
from pathlib import Path
import signal
import socket
import time
ownership = Path('/tmp/scara-pwm7.lock').open('a')
flock(ownership, LOCK_EX | LOCK_NB)
gpio = Path('/sys/class/gpio/gpio40')
if not gpio.is_dir():
    (gpio.parent / 'export').write_text('40')
(gpio / 'direction').write_text('low')
attract = gpio / 'value'
chip = next(chip for chip in Path('/sys/class/pwm').glob('pwmchip*')
            if '/ff360030.pwm/' in str(chip.resolve()))
pwm = chip / 'pwm0'
if not pwm.is_dir():
    (chip / 'export').write_text('0')
duty_cycle = pwm / 'duty_cycle'
if (pwm / 'polarity').read_text().strip() != 'normal':
    raise RuntimeError('Unexpected PWM7 polarity')
if int((pwm / 'period').read_text()) == 0:
    (pwm / 'period').write_text('2000000')
duty_cycle.write_text('0')
if (pwm / 'enable').read_text().strip() != '1':
    (pwm / 'enable').write_text('1')

def write(path, value):
    value = str(value)
    path.write_text(value)
    if path.read_text().strip() != value:
        raise RuntimeError('H-bridge output feedback mismatch')

def neutral():
    write(duty_cycle, 0)
    write(attract, 0)

def stop(*_):
    raise SystemExit(0)

for event in (signal.SIGHUP, signal.SIGINT, signal.SIGTERM):
    signal.signal(event, stop)
try:
    neutral()
    with socket.socket() as listener:
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind(('127.0.0.1', 18189))
        listener.listen(1)
        listener.settimeout(5)
        print('BRIDGE_READY', flush=True)
        connection, _ = listener.accept()
        with connection, connection.makefile('rb') as commands:
            connection.settimeout(.75)
            connection.sendall(b'BRIDGE_OK\\n')
            for line in commands:
                request = line.strip().decode('ascii')
                if request == 'keep':
                    continue
                if request == 'hold':
                    write(attract, 1)
                elif request == 'off':
                    neutral()
                elif request == 'quit':
                    break
                else:
                    raise ValueError('Expected hold, off or keep')
                reply = b'BRIDGE_OK\\n'
                connection.sendall(reply)
finally:
    neutral()
'''


def remote_python(script, *args):
    return 'exec env PYTHONDONTWRITEBYTECODE=1 python3 -u -c ' + ' '.join(map(shlex.quote, (script, *args)))


def adb_command(*args):
    return subprocess.check_output([str(ADB), *ADB_TARGET, *args], text=True, timeout=4,
                                   creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0)).strip()


# ---------板端进程收发区---------
# 标准输出由后台线程逐行放进队列，主线程用匹配条件等候本次回复。
class Lines:
    def __init__(self, command):
        self.lines = queue.Queue()
        self.process = subprocess.Popen([str(ADB), *ADB_TARGET, 'shell', command], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding='utf-8',
                                        errors='replace', bufsize=1, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        self.reader = threading.Thread(target=self.receive, daemon=True)
        self.reader.start()

    def receive(self):
        with self.process.stdout as stream:
            for line in stream:
                self.lines.put(line.strip())
        self.lines.put(None)

    def send(self, line):
        self.process.stdin.write(line + '\n')
        self.process.stdin.flush()

    def read(self, match, seconds, poll=None):
        deadline = time.monotonic() + seconds
        last = ''
        while (remaining := deadline - time.monotonic()) > 0:
            try:
                line = self.lines.get(timeout=0 if poll else remaining)
            except queue.Empty:
                if poll:
                    poll()
                continue
            if line is None:
                raise RuntimeError(f'板端进程退出 {self.process.poll()}，{last}')
            result = match(line)
            if result is not None:
                return result
            last = line[:200]
        raise TimeoutError(f'板端响应超时，{last}')

    def expect(self, token, seconds, poll=None):
        return self.read(lambda line: line if line == token else None, seconds, poll)

    def close(self):
        try:
            self.process.stdin.close()
        except OSError:
            pass
        try:
            return self.process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            self.process.terminate()
            return self.process.wait(timeout=2)


# ---------电磁铁会话区---------
class Magnet:
    def __init__(self, poll):
        # 板上的旧 ADB 限制命令长度，因此压缩脚本后再传输。
        payload = base64.b64encode(zlib.compress(BRIDGE_SCRIPT.encode('utf-8'))).decode('ascii')
        bootstrap = 'import base64, sys, zlib; exec(zlib.decompress(base64.b64decode(sys.argv[1])))'
        self.process = Lines(remote_python(bootstrap, payload))
        self.port = None
        self.socket = None
        self.reply = b''
        try:
            # 先等板端监听就绪，再通过 ADB 转发端口连接并核对首个回执。
            self.process.expect('BRIDGE_READY', 4, poll)
            self.port = int(adb_command('forward', 'tcp:0', 'tcp:18189'))
            self.socket = socket.create_connection(('127.0.0.1', self.port), timeout=.4)
            self.socket.settimeout(.02)
            self.expect(poll)
        except BaseException:
            self.close()
            raise

    def send(self, command):
        self.socket.sendall(command.encode('ascii') + b'\n')

    def expect(self, poll):
        deadline = time.monotonic() + .5
        while b'\n' not in self.reply and time.monotonic() < deadline:
            poll()
            # H 桥没有回执时继续处理 CAN，避免每轮都等套接字超时。
            if not select.select([self.socket], [], [], 0)[0]:
                continue
            try:
                data = self.socket.recv(256)
            except TimeoutError:
                continue
            if not data:
                raise RuntimeError('H 桥连接已关闭')
            self.reply += data
        result, newline, self.reply = self.reply.partition(b'\n')
        status, _, pulse_ms = result.partition(b' ')
        if not newline or status != b'BRIDGE_OK':
            raise RuntimeError('H 桥动作回读失败')
        return float(pulse_ms) if pulse_ms else None

    def close(self):
        if self.socket is not None:
            self.socket.close()
            self.socket = None
        try:
            self.process.close()
        finally:
            if self.port is not None:
                adb_command('forward', '--remove', f'tcp:{self.port}')
                self.port = None


FIELD_Z = {'speed_kp_milli': 1480,
 'speed_ki_milli': 100000,
 'voltage_limit_mv': 40000,
 'brake_deg_s2': 5200,
 'descent_brake_deg_s2': 5000,
 'descent_brake_ki_permille': 950,
 'release_acceleration_deg_s2': 5700,
 'z_settle_gain_milli': 24000}

# 90 格实测所用的驱动调参只影响 Windows 台架。
FIELD_Z['acceleration_deg_s2'] = 5700
FIELD_ROTARY = {
    '2': {'acceleration_deg_s2': 220, 'brake_deg_s2': 75},
    '3': {'acceleration_deg_s2': 360, 'brake_deg_s2': 125},
}


class Bench:
    def __init__(self, config):
        self.config = config
        self.drive = self.bridge = self.pikafish = self.npu = None
        self.npu_pid = self.local_port = None
        self.shared_npu_port = int(os.environ.get('SCARA_SHARED_NPU_PORT', '0')) or None
        self.height = config['z']['travel_deg']
        self.travel = self.height
        self.last_keep = 0.
        self.bus = threading.Lock()
        self.poll_done = threading.Event()
        self.keepalive = None
        self.bus_error = None

    def prepare(self):
        return input('确认棋盘区域畅通，回车进入观察位。 ').strip() in ('', 'ready')

    def confirm_opening(self, seen):
        for offset in range(0, len(seen), 9):
            print(seen[offset:offset + 9])
        return input('核对开局盘面，回车确认。 ').strip() in ('', 'ready')

    def state(self, history, board, result):
        print(f'棋谱 {history}  结果 {result}', flush=True)
        for offset in range(0, len(board), 9):
            print(board[offset:offset + 9])
        return True

    def wait_human(self):
        while True:
            try:
                command = input('在实盘走子，移开手后回车确认，quit 退出。 ').strip().lower()
            except EOFError:
                return False
            if command in ('', 'ready'):
                return True
            if command == 'quit':
                return False

    def preview(self, jpeg):
        target = ROOT / 'output/bench/preview.jpg'
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(jpeg)
        return True

    def drive_open(self):
        PROFILE.update(FIELD_Z, rotary_ramps=FIELD_ROTARY, j3_speed_gains=(1650, 18000),
                       j3_settle_gain_milli=16000)
        self.drive = Drive()
        self.drive.read_initial()
        for node, gains, limit, settle in ((1, (1480, 100000), 40000, 24000),
                                          (3, (1650, 18000), 0, 16000)):
            if self.drive.states[node]['power']:
                self.drive.idle(node)
            self.drive.command(node, SET_SPEED_GAINS, *gains, c=limit, d=settle)
        self.height = self.drive.states[1]['position']
        self.keepalive = threading.Thread(target=self.keep_bus, daemon=True)
        self.keepalive.start()
        return True

    def keep_bus(self):
        # 等人走棋、看图或等引擎时也要有 CAN 心跳，保持轴端控制。
        while not self.poll_done.wait(.005):
            with self.bus:
                try:
                    self.drive.poll()
                    self.drive.healthy()
                except Exception as error:
                    self.bus_error = error
                    print(f'CAN 保持失败：{error}', file=sys.stderr, flush=True)
                    self.drive.stop()
                    return

    def check_bus(self):
        if self.bus_error is not None:
            raise RuntimeError('CAN 保持失败') from self.bus_error

    def drive_pose(self):
        with self.bus:
            self.check_bus()
            self.drive.poll()
            self.drive.healthy()
            return tuple(self.drive.states[n]['position'] for n in (1, 2, 3))

    def move_z(self, target, speed):
        with self.bus:
            self.check_bus()
            self.drive.z(target, high=self.travel, speed_limit=speed)
            self.height = target
            return True

    def move_xy(self, j2, j3, speed2, speed3):
        with self.bus:
            self.check_bus()
            z = self.drive.states[1]
            if not z['stationary'] or abs(z['position'] - self.travel) > 12:
                raise RuntimeError('J1 搬运高度未确认')
            # 已到位的轴继续保持。固件 MOVE 的速度字段接受正数。
            self.drive.xy(j2, j3, max(.1, speed2), max(.1, speed3), force_sync=True)
            return True

    def poll_bridge(self):
        if self.bridge is not None and time.monotonic() - self.last_keep >= .12:
            self.bridge.send('keep')
            self.last_keep = time.monotonic()

    def magnet(self, on):
        with self.bus:
            if on:
                self.check_bus()
            return self.set_magnet(on)

    def set_magnet(self, on):
        if self.drive is None:
            return not on
        if self.bridge is None:
            self.bridge = Magnet(self.drive.poll)
            self.last_keep = time.monotonic()
            self.drive.on_poll = self.poll_bridge
        if on:
            def at_height():
                return all(s['stationary'] for s in self.drive.states.values()) and abs(
                    self.drive.states[1]['position'] - self.height) <= 4.5
            self.drive.wait(at_height, .5)
        try:
            self.bridge.send('hold' if on else 'off')
            self.bridge.expect(self.drive.poll)
            return True
        finally:
            if not on:
                bridge, self.bridge = self.bridge, None
                self.drive.on_poll = None
                bridge.close()

    def hold_wait(self, milliseconds):
        time.sleep(milliseconds / 1000)
        self.check_bus()
        return True

    def stop(self):
        with self.bus:
            return self.drive is None or (self.drive.stop() and self.bus_error is None)

    def engine_open(self, directory):
        self.pikafish = Lines('cd ' + shlex.quote(directory) + ' && ulimit -v 140000 && exec ./pikafish')
        return True

    def engine_write(self, message):
        for line in message.splitlines():
            self.pikafish.send(line)
        return True

    def engine_line(self, seconds):
        return self.pikafish.read(lambda line: line, seconds)

    def close_engine(self):
        if self.pikafish is not None:
            engine, self.pikafish = self.pikafish, None
            try:
                if engine.process.poll() is None:
                    engine.send('quit')
            except OSError:
                pass
            finally:
                engine.close()
        return True

    def open_vision(self, model_path):
        if model_path != MODEL:
            raise RuntimeError('板端模型路径与本次已核对模型不一致')
        # 板重启后准备 NPU；磁铁由独占的 H 桥会话初始化。
        if 'SCARA_IO_READY' not in adb_command('shell', BOARD_BOOTSTRAP).splitlines():
            raise RuntimeError('板端NPU或电磁铁控制脚初始化失败')
        if self.shared_npu_port is not None:
            connection = HTTPConnection('127.0.0.1', self.shared_npu_port, timeout=3)
            try:
                connection.request('GET', '/health')
                response = connection.getresponse()
                if response.status != 200 or json.loads(response.read()).get('model_sha256') != MODEL_SHA:
                    raise RuntimeError('已有 NPU 服务的模型与当前配置不符')
            finally:
                connection.close()
        # KeyboardInterrupt is allowed to unwind any Python hardware call before returning to C++.
        signal.signal(signal.SIGINT, signal.default_int_handler)
        return True

    def infer(self, data, frame):
        try:
            if self.npu is None and self.shared_npu_port is None:
                self.npu = Lines('echo NPU_PID=$$; exec python3 -u /userdata/scara-yolo-v3/board_npu.py '
                                 f'--model {MODEL} --model-sha256 {MODEL_SHA} --bind 127.0.0.1 '
                                 f'--client 127.0.0.1 --port {NPU_PORT}')
                self.npu_pid = self.npu.read(lambda line: int(line[8:]) if line.startswith('NPU_PID=') else None, 4)
                self.npu.expect(f'READY http://127.0.0.1:{NPU_PORT}/', 10)
                self.local_port = int(adb_command('forward', 'tcp:0', f'tcp:{NPU_PORT}'))
            # 把本帧 RGB 字节和帧号送到推理服务，原样交回张量包，由 C++ 解码。
            connection = HTTPConnection('127.0.0.1', self.shared_npu_port or self.local_port, timeout=5)
            try:
                connection.request('POST', '/infer', body=data, headers={'X-Frame-ID': frame})
                response = connection.getresponse()
                packet = response.read()
                if response.status != 200:
                    raise RuntimeError(f'RV1106 推理端口 {response.status}：{packet[:120]!r}')
                return packet
            finally:
                connection.close()
        except BaseException:
            self.close_vision()
            raise

    def close_vision(self):
        if self.npu is not None:
            npu, self.npu = self.npu, None
            pid, self.npu_pid = self.npu_pid, None
            local_port, self.local_port = self.local_port, None
            try:
                if npu.process.poll() is None and pid:
                    adb_command('shell', f'kill -TERM {pid}')
                npu.close()
            finally:
                if local_port is not None:
                    adb_command('forward', '--remove', f'tcp:{local_port}')
        return True

    def close(self):
        self.poll_done.set()
        if self.keepalive is not None:
            self.keepalive.join()
        try:
            self.close_vision()
            self.close_engine()
        finally:
            if self.bridge:
                self.bridge.close()
                self.bridge = None
            if self.drive:
                self.drive.close()
                self.drive = None
        return True


def main():
    selected = os.environ.get('SCARA_SITE')
    if not selected:
        raise RuntimeError('请将 SCARA_SITE 指向本机已复核的安装表，包含盘外弃子位驱动角。')
    path = Path(selected).resolve()
    config = tomllib.loads(path.read_text(encoding='utf-8-sig'))
    if path == ROOT / 'tests/fixtures/classroom.toml':
        raise RuntimeError('离线夹具不可用于实机')
    camera = config['camera']['url']
    binary_dir = Path(os.environ.get('SCARA_BENCH_BIN', ROOT/'build/bench/bin')).resolve()
    os.environ['OPENCV_FFMPEG_CAPTURE_OPTIONS'] = 'rtsp_transport;tcp'
    with os.add_dll_directory(str(binary_dir)):
        dll = ctypes.PyDLL(str(binary_dir/'scara_usb_game.dll'))
        run = dll.run_usb_game
        run.argtypes = ctypes.py_object, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p
        run.restype = ctypes.c_int
        os.chdir(ROOT)
        return run(Bench(config), str(path).encode('utf-8'), MODEL.encode(), camera.encode())


if __name__ == '__main__':
    raise SystemExit(main())
