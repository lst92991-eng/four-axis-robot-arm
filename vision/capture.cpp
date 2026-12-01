// 通过 V4L2 打开 ISP 主路，按需同步读取下一帧 BGR 原图。
#include "capture.hpp"

namespace scara
{
//---------析构与打开区---------
Camera::~Camera()
{
    close();
}

bool Camera::open()
{
    // 按 V4L2 打开 ISP 主路 /dev/video11。
    if (!video_.open("/dev/video11", cv::CAP_V4L2))
        return false;

    // 请求 1280×720 原图，让棋盘标定与模型裁剪共用同一分辨率。
    video_.set(cv::CAP_PROP_FRAME_WIDTH, Width);
    video_.set(cv::CAP_PROP_FRAME_HEIGHT, Height);

    // 将采集缓冲缩短为 1 帧，减少等待期间积压的旧画面。
    video_.set(cv::CAP_PROP_BUFFERSIZE, 1);
    return true;
}

//---------同步取帧区---------
cv::Mat Camera::read()
{
    // 每次返回一张独立的 BGR 图像，采集失败时返回空图。
    cv::Mat frame;
    video_.read(frame);
    return frame;
}

//---------关闭相机区---------
void Camera::close()
{
    // 归还 V4L2 设备句柄，便于下次重新打开相机。
    video_.release();
}
} // namespace scara
