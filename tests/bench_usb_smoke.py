"""Load the Windows bridge and check failed open reaches stop, off and close."""
import ctypes
from pathlib import Path
import sys

class RefusingDrive:
    def __init__(self):
        self.calls = []

    def prepare(self):
        self.calls.append('prepare')
        return True

    def drive_open(self):
        self.calls.append('open')
        raise RuntimeError('injected drive open failure')

    def stop(self):
        self.calls.append('stop')
        return True

    def magnet(self, on):
        assert not on
        self.calls.append('off')
        return True

    def close(self):
        self.calls.append('close')
        return True

driver = RefusingDrive()
dll = ctypes.PyDLL(str(Path(sys.argv[1]).resolve()))
run = dll.run_usb_game
run.argtypes = ctypes.py_object, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p
run.restype = ctypes.c_int
assert run(driver, b'tests/fixtures/classroom.toml', b'test-model', b'') == 1
assert driver.calls == ['prepare', 'open', 'stop', 'off', 'close'], driver.calls
