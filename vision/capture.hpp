// 封装板载相机的采集分辨率、设备句柄与同步取帧接口。
#pragma once
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>

namespace scara
{
//---------相机采集类---------
class Camera
{
public:
    // 棋盘标定和识别共用的原图宽高，单位像素。
    static constexpr int Width = 1280;
    static constexpr int Height = 720;

    // 离开作用域时自动关闭相机，释放底层设备句柄。
    ~Camera();

    // 打开 SC3336 的 V4L2 主路并设置标定分辨率，成功返回 true。
    bool open();
    // 从已打开的相机同步读取下一帧 BGR 原图，失败返回空图。
    cv::Mat read();
    // 释放相机句柄与采集缓冲。
    void close();

private:
    // 当前相机实例独占的 V4L2 采集句柄。
    cv::VideoCapture video_;
};
} // namespace scara
