// RV1106 上的模型加载、推理和释放。
#include "yolo.hpp"
#include "models/xiangqi14-local-v3/rknn_buffers.hpp"

namespace scara
{
//---------模型与缓冲区---------
// 模型上下文标识此局的 RKNN 会话，零表示没有活动模型。
static rknn_context context = 0;
// 绑定一张 RGB 输入和三路输出的设备缓冲，整局由该模型共用。
static RknnBuffers buffers;

//---------打开模型区---------
// 从 path 加载模型并绑定张量缓冲。模型和缓冲均就绪返回 true，任一步失败返回 false。
bool Yolo_open(std::string path)
{
    // 再次打开时先释放旧模型，正常对局只加载一次。
    if (context)
        Yolo_close();

    // 把模型文件路径交给 RKNN，模型初始化成功后才能准备输入输出。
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
// 将 RGB 图送进已打开的模型。成功时把原图尺度的检测写入 pieces 并返回 true，NPU 执行失败返回 false。
bool Yolo_run(const cv::Mat &rgb, cv::Point origin, std::vector<Detection> &pieces)
{
    // 输入已绑定到 NPU 内存，按实际行距写入 RGB 像素。
    const cv::Mat &input = buffers.input;
    rgb.copyTo(input);

    // 执行一次单帧推理，RKNN 返回成功后才读取本次输出。
    int status = rknn_run(context, nullptr);
    if (status != 0)
        return false;

    // 用裁剪起点把三路输出中的检测框还原到原图。
    pieces = Vision_decode(buffers.heads, origin);
    return true;
}

//---------关闭模型区---------
// 释放已绑定的张量和模型上下文，允许下次开局重新准备。
void Yolo_close()
{
    // 先交回张量内存，再销毁模型上下文。
    for (auto *buffer : buffers.memory)
    {
        if (buffer)
            rknn_destroy_mem(context, buffer);
    }

    // 缓冲交回后才销毁运行模型，张量释放需要有效上下文。
    if (context)
        rknn_destroy(context);

    // 清空旧缓冲描述和会话标识，防止下一轮复用已经释放的资源。
    buffers = {};
    context = 0;
}
} // namespace scara
