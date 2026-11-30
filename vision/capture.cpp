// 主线程按需读取下一帧 BGR 原图，随后交给 YOLO。
#include "capture.hpp"
#include <opencv2/videoio.hpp>

namespace scara
{
//---------相机区---------
static cv::VideoCapture video;

bool Camera_open()
{
    // 按照 V4L2 打开 ISP 主路，沿用标定时的图像尺寸。
    bool opened = video.open("/dev/video11", cv::CAP_V4L2);
    if (!opened)
        return false;

    video.set(cv::CAP_PROP_FRAME_WIDTH, ImageWidth);
    video.set(cv::CAP_PROP_FRAME_HEIGHT, ImageHeight);

    // 对局期间相机常开，缩短采集端排队以减少等人和搬棋期间的旧帧。
    video.set(cv::CAP_PROP_BUFFERSIZE, 1);
    return true;
}

//---------同步取帧区---------
cv::Mat Camera_read()
{
    // 从相机读取一帧 BGR 原图。
    cv::Mat frame;
    video.read(frame);
    return frame;
}

//---------关闭相机区---------
void Camera_close()
{
    video.release();
}
} // namespace scara
