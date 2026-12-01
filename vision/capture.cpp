// 主线程按需读取下一帧 BGR 原图，随后交给 YOLO。
#include "capture.hpp"
#include <opencv2/videoio.hpp>

namespace scara
{
//---------相机区---------
// 保存整局共用的 V4L2 采集句柄，读盘时从这里同步取原图。
static cv::VideoCapture video;

// 打开 ISP 主路并请求标定尺寸。设备句柄打开返回 true，失败返回 false。
bool Camera_open()
{
    // 按照 V4L2 打开 ISP 主路，沿用标定时的图像尺寸。
    bool opened = video.open("/dev/video11", cv::CAP_V4L2);
    if (!opened)
        return false;

    // 请求 1280×720 原图，让棋盘像素表和模型裁剪坐标沿用同一分辨率。
    video.set(cv::CAP_PROP_FRAME_WIDTH, ImageWidth);
    video.set(cv::CAP_PROP_FRAME_HEIGHT, ImageHeight);

    // 对局期间相机常开，缩短采集端排队以减少等人和搬棋期间的旧帧。
    video.set(cv::CAP_PROP_BUFFERSIZE, 1);
    return true;
}

//---------同步取帧区---------
// 取下一张 BGR 原图交给视觉调用方，采集失败由空图体现。
cv::Mat Camera_read()
{
    // 调用者每次得到一张独立的 BGR 帧，供后续裁剪或尺寸校验。
    cv::Mat frame;
    video.read(frame);
    return frame;
}

//---------关闭相机区---------
// 整局结束后释放 ISP 主路和采集缓冲。
void Camera_close()
{
    // 归还 V4L2 句柄，让下次开局可以重新打开设备。
    video.release();
}
} // namespace scara
