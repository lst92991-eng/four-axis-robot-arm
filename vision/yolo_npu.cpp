// RV1106 上的模型加载、推理和释放。
#include "yolo.hpp"
#include "models/xiangqi14-local-v3/rknn_buffers.hpp"

namespace scara
{
//---------模型与缓冲区---------
static rknn_context context = 0;
static RknnBuffers buffers;

//---------打开模型区---------
bool Yolo_open(std::string path)
{
    // 再次打开时先释放旧模型，正常对局只加载一次。
    if (context)
        Yolo_close();

    char *modelPath = path.data();
    int status = rknn_init(&context, modelPath, 0, 0, nullptr);
    if (status != 0)
        return false;

    // 申请并绑定推理输入和三路输出。部分申请失败时也要释放。
    bool ready = bindModelBuffers(context, buffers);
    if (!ready)
        Yolo_close();

    return ready;
}

//---------单帧推理区---------
bool Yolo_run(const cv::Mat &rgb, cv::Point origin, std::vector<Detection> &pieces)
{
    // 输入已绑定到 NPU 内存，按实际行距写入 RGB 像素。
    const cv::Mat &input = buffers.input;
    rgb.copyTo(input);

    int status = rknn_run(context, nullptr);
    if (status != 0)
        return false;

    // 用裁剪起点把三路输出中的检测框还原到原图。
    pieces = Vision_decode(buffers.heads, origin);
    return true;
}

//---------关闭模型区---------
void Yolo_close()
{
    // 先交回张量内存，再销毁模型上下文。
    for (auto *buffer : buffers.memory)
    {
        if (buffer)
            rknn_destroy_mem(context, buffer);
    }

    if (context)
        rknn_destroy(context);

    buffers = {};
    context = 0;
}
} // namespace scara
