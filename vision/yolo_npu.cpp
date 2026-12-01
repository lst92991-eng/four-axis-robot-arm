// RV1106 上的模型加载、单帧推理和资源释放。
#include "yolo.hpp"
#include "third_party/rknn_yolo/rknn_buffers.hpp"

namespace scara
{
//---------模型内部状态区---------
struct YoloDetector::State
{
    // 模型上下文标识当前检测器持有的 RKNN 会话，零表示未打开。
    rknn_context context = 0;
    // 绑定一张 RGB 输入和三路输出的设备缓冲，随当前检测器生命周期管理。
    RknnBuffers buffers;
};

//---------析构与打开模型区---------
YoloDetector::~YoloDetector()
{
    close();
}

bool YoloDetector::open(std::string path)
{
    // 再次打开时先释放旧模型与缓冲，避免重复加载造成设备内存泄漏。
    close();

    state_ = new State{};
    char *modelPath = path.data();
    int status = rknn_init(&state_->context, modelPath, 0, 0, nullptr);
    if (status != 0)
    {
        delete state_;
        state_ = nullptr;
        return false;
    }

    // 申请并绑定推理输入和三路输出，任一步失败时统一由 close() 回收。
    if (!bindModelBuffers(state_->context, state_->buffers))
    {
        close();
        return false;
    }
    return true;
}

//---------单帧推理区---------
bool YoloDetector::run(const cv::Mat &rgb, cv::Point origin, std::vector<Detection> &pieces)
{
    if (!state_ || !state_->context)
        return false;

    // 输入已绑定到 NPU 内存，按实际行距写入 RGB 像素。
    const cv::Mat &input = state_->buffers.input;
    rgb.copyTo(input);

    // 执行一次单帧推理，RKNN 返回成功后才解码本次输出。
    int status = rknn_run(state_->context, nullptr);
    if (status != 0)
        return false;

    // 用裁剪起点把三路输出中的检测框还原到原图坐标。
    pieces = Vision_decode(state_->buffers.heads, origin);
    return true;
}

//---------关闭模型区---------
void YoloDetector::close()
{
    if (!state_)
        return;

    // 先交回张量内存，再销毁模型上下文。
    for (auto *buffer : state_->buffers.memory)
    {
        if (buffer)
            rknn_destroy_mem(state_->context, buffer);
    }

    if (state_->context)
        rknn_destroy(state_->context);

    delete state_;
    state_ = nullptr;
}
} // namespace scara
