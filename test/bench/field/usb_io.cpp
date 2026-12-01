// Windows 台架通过设备实体类方法桥接 USB-CAN、RTSP 视频流和 Python 回调。
#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "app/game.hpp"
#include "third_party/pikafish/uci_pipe.hpp"
#include "third_party/rknn_yolo/postprocess.hpp"
#include <opencv2/videoio.hpp>
#include <opencv2/imgcodecs.hpp>
#include <chrono>
#include <condition_variable>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace scara
{
struct ReleasePy { void operator()(PyObject *p) const { Py_XDECREF(p); } };
using Ref = std::unique_ptr<PyObject, ReleasePy>;
static PyObject *field = nullptr;
static cv::VideoCapture streamCapture;
static cv::Mat original;
static cv::Mat latestFrame;
static std::mutex cameraMutex;
static std::condition_variable frameReady;
static std::thread cameraReader;
static bool cameraRunning = false;
static bool cameraOpen = false;
static uint64_t cameraSequence = 0;
struct ReleaseGil
{
    PyThreadState *state = PyEval_SaveThread();
    ~ReleaseGil() { PyEval_RestoreThread(state); }
};
static std::string streamUrl;
static uint64_t frameNumber = 0;
static bool visionReady = false;
static auto deadline = std::chrono::steady_clock::now();

static Ref require(PyObject *p)
{
    if (p) return Ref(p);
    PyObject *kind = nullptr, *error = nullptr, *trace = nullptr;
    PyErr_Fetch(&kind, &error, &trace);
    Ref a(kind), b(error), c(trace), detail(error ? PyObject_Str(error) : nullptr);
    const char *text = detail ? PyUnicode_AsUTF8(detail.get()) : nullptr;
    std::string message = text ? text : "台架设备调用失败";
    PyErr_Clear();
    throw std::runtime_error(message);
}

static bool accepted(PyObject *value)
{
    try { return PyObject_IsTrue(require(value).get()) == 1; }
    catch (const std::exception &error) { std::cerr << error.what() << '\n'; return false; }
}

bool Drive::open() { return accepted(PyObject_CallMethod(field, "drive_open", nullptr)); }
bool Drive::readPose(DrivePose &pose)
{
    try
    {
        auto result = require(PyObject_CallMethod(field, "drive_pose", nullptr));
        if (!PyArg_ParseTuple(result.get(), "ddd", &pose.zDeg, &pose.xy.j2Deg, &pose.xy.j3Deg))
            require(nullptr);
        return true;
    }
    catch (const std::exception &error) { std::cerr << error.what() << '\n'; return false; }
}
bool Drive::moveZ(double target, double speed) { return accepted(PyObject_CallMethod(field, "move_z", "dd", target, speed)); }
bool Drive::moveXY(JointTarget target, double a, double b)
{
    return accepted(PyObject_CallMethod(field, "move_xy", "dddd", target.j2Deg, target.j3Deg, a, b));
}
bool Drive::setMagnet(bool on) { return accepted(PyObject_CallMethod(field, "magnet", "i", int(on))); }
bool Drive::wait(int ms) { return accepted(PyObject_CallMethod(field, "hold_wait", "i", ms)); }
bool Drive::stop() { return accepted(PyObject_CallMethod(field, "stop", nullptr)); }

static std::string boardText(const Board &board)
{
    std::string text;
    for (const auto &row : board) text.append(row.data(), row.size());
    return text;
}

bool Operator::prepare() { return accepted(PyObject_CallMethod(field, "prepare", nullptr)); }
bool Operator::confirmOpening(const Board &board)
{
    return accepted(PyObject_CallMethod(field, "confirm_opening", "s", boardText(board).c_str()));
}
void Operator::note(const char *message) { std::cerr << message << '\n'; }
void Operator::show(const ChessGame &game)
{
    std::string moves;
    for (const Move &move : game.moves())
    {
        if (!moves.empty()) moves += ' ';
        moves += std::to_string(move.fromRow) + "," + std::to_string(move.fromCol) + "→" +
                 std::to_string(move.toRow) + "," + std::to_string(move.toCol);
    }
    require(PyObject_CallMethod(field, "state", "ssi", moves.c_str(), boardText(game.board()).c_str(), int(game.result())));
}

bool Operator::waitHuman()
{
    return accepted(PyObject_CallMethod(field, "wait_human", nullptr));
}

bool UciPipe_open(const std::string &dir) { return accepted(PyObject_CallMethod(field, "engine_open", "s", dir.c_str())); }
bool UciPipe_write(const std::string &text, int timeoutMs)
{
    deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    return accepted(PyObject_CallMethod(field, "engine_write", "s", text.c_str()));
}
bool UciPipe_readLine(std::string &line)
{
    auto left = std::chrono::duration<double>(deadline - std::chrono::steady_clock::now()).count();
    if (left <= 0) return false;
    try
    {
        auto reply = require(PyObject_CallMethod(field, "engine_line", "d", left));
        const char *text = PyUnicode_AsUTF8(reply.get());
        if (!text) require(nullptr);
        line = text;
        return true;
    }
    catch (const std::exception &error) { Operator().note(error.what()); return false; }
}
void UciPipe_close() { accepted(PyObject_CallMethod(field, "close_engine", nullptr)); }

static void readCameraStream()
{
    // RTSP 流持续解码，等人或搬棋期间也不积压在应用读帧处。
    try
    {
        while (true)
        {
            cv::Mat frame;
            if (!streamCapture.read(frame))
                break;

            std::lock_guard<std::mutex> lock(cameraMutex);
            if (!cameraRunning)
                return;
            latestFrame = frame;
            ++cameraSequence;
            frameReady.notify_all();
        }
    }
    catch (const std::exception &error)
    {
        Operator().note(error.what());
    }
    std::lock_guard<std::mutex> lock(cameraMutex);
    cameraRunning = false;
    frameReady.notify_all();
}

Camera::~Camera() { close(); }

bool Camera::open()
{
    close();
    ReleaseGil release;
    if (!streamCapture.open(streamUrl, cv::CAP_FFMPEG,
                            {cv::CAP_PROP_OPEN_TIMEOUT_MSEC, 5000, cv::CAP_PROP_READ_TIMEOUT_MSEC, 5000}))
        return false;

    cameraOpen = true;
    cameraRunning = true;
    cameraSequence = 0;
    cameraReader = std::thread(readCameraStream);
    return true;
}

cv::Mat Camera::read()
{
    ReleaseGil release;
    std::unique_lock<std::mutex> lock(cameraMutex);
    uint64_t previous = cameraSequence;
    bool available = frameReady.wait_for(lock, std::chrono::seconds(5), [previous] {
        return !cameraRunning || cameraSequence != previous;
    });

    if (!available || !cameraRunning)
        return {};

    // 预览可绘制自己的副本，后台线程继续交付原图。
    original = latestFrame.clone();
    return original;
}

void Camera::close()
{
    if (!cameraOpen)
        return;
    cameraOpen = false;
    ReleaseGil release;
    {
        std::lock_guard<std::mutex> lock(cameraMutex);
        cameraRunning = false;
        frameReady.notify_all();
    }
    if (cameraReader.joinable())
        cameraReader.join();

    streamCapture.release();
    latestFrame.release();
    original.release();
}

YoloDetector::~YoloDetector() { close(); }

bool YoloDetector::open(std::string path)
{
    visionReady = accepted(PyObject_CallMethod(field, "open_vision", "s", path.c_str()));
    return visionReady;
}

// 原硬件服务的张量解包和校验，保留发布版的坐标与量化规则。
static void inferPieces(const cv::Mat &input, const std::string &frameId, cv::Point crop, std::vector<Detection> &pieces)
{
    auto packet = require(PyObject_CallMethod(field, "infer", "y#s", input.ptr<char>(),
                                               Py_ssize_t(input.total() * input.elemSize()), frameId.c_str()));
    char *data = nullptr;
    Py_ssize_t size = 0;
    if (PyBytes_AsStringAndSize(packet.get(), &data, &size) < 0)
        require(nullptr);
    // 回复的前 4 字节是元数据长度，随后是元数据文本和三段 INT8 张量。
    uint32_t headerSize = 0;
    if (size < 4) throw std::runtime_error("NPU回复不完整");
    std::memcpy(&headerSize, data, sizeof(headerSize));
    if (headerSize == 0 || headerSize > 16384 || size_t(size) < 4 + size_t(headerSize))
        throw std::runtime_error("NPU元数据长度错误");
    cv::FileStorage meta(std::string(data + 4, headerSize), cv::FileStorage::READ | cv::FileStorage::MEMORY);
    // 先核对回复帧号和输出个数，确保三个张量都来自本次请求。
    if (std::string(meta["frame_id"]) != frameId || meta["outputs"].size() != YoloHeads)
        throw std::runtime_error("NPU回复帧号或输出数不符");
    size_t offset = 4 + headerSize;
    YoloHead heads[YoloHeads];
    for (int i = 0; i < YoloHeads; ++i)
    {
        const int width = YoloGrid[i];
        auto attr = meta["outputs"][i];
        auto shape = attr["dims"];
        const int stride = int(attr["w_stride"]);
        const float scale = float(attr["scale"]);
        const size_t bytes = size_t(width) * width * YoloChannels;
        // 核对 NHWC 形状、INT8 类型、行宽和有效字节数，再把数据交给解码器。
        if (shape.size() != 4 || int(shape[0]) != 1 || int(shape[1]) != width ||
            int(shape[2]) != width || int(shape[3]) != YoloChannels || int(attr["type"]) != 2 ||
            int(attr["fmt"]) != 1 || bytes > size_t(size) - offset ||
            (stride != 0 && stride != width) || !(scale > 0))
            throw std::runtime_error("NPU张量格式不符");
        // 输出描述直接引用 packet 中的数据，本次解码在 packet 释放前完成。
        heads[i] = {reinterpret_cast<const int8_t *>(data + offset), size_t(width) * YoloChannels,
                    int(attr["zero_point"]), scale};
        offset += bytes;
    }
    if (offset != size_t(size)) throw std::runtime_error("NPU回复有多余数据");
    pieces = Vision_decode(heads, crop);
}

bool YoloDetector::run(const cv::Mat &rgb, cv::Point crop, std::vector<Detection> &pieces)
{
    try
    {
        inferPieces(rgb, std::to_string(++frameNumber), crop, pieces);
        YoloDetector::draw(original, pieces);
        std::vector<unsigned char> jpeg;
        {
            ReleaseGil release;
            if (!cv::imencode(".jpg", original, jpeg)) return false;
        }
        require(PyObject_CallMethod(field, "preview", "y#", jpeg.data(), Py_ssize_t(jpeg.size())));
        return true;
    }
    catch (const std::exception &error) { Operator().note(error.what()); return false; }
}

void YoloDetector::close()
{
    if (visionReady) accepted(PyObject_CallMethod(field, "close_vision", nullptr));
    visionReady = false;
}
} // namespace scara

extern "C" __declspec(dllexport)
int run_usb_game(PyObject *callbacks, const char *installation, const char *model, const char *camera)
{
    using namespace scara;
    field = callbacks;
    streamUrl = camera;
    frameNumber = 0;
    int code = 1;
    try { code = Game_run(installation, model); }
    catch (const std::exception &error)
    {
        Operator().note(error.what());
        Drive drive;
        drive.stop();
        drive.setMagnet(false);
    }
    if (!accepted(PyObject_CallMethod(field, "close", nullptr))) code = 1;
    field = nullptr;
    return code;
}
