// 约定板载相机的采集分辨率和同步取帧接口。
#pragma once
#include <opencv2/core.hpp>

namespace scara
{
//---------相机采集接口区---------
// 棋盘标定和识别共用的原图宽度，单位像素。
constexpr int ImageWidth = 1280;
// 原图高度，单位像素。棋盘像素坐标与模型裁剪以此分辨率为准。
constexpr int ImageHeight = 720;

// 打开 SC3336 的 V4L2 主路并请求标定分辨率。设备打开返回 true，打开失败返回 false。
bool Camera_open();
// 从已打开的相机同步取下一帧 BGR 原图。采集失败时返回空图，尺寸由核盘入口检查。
cv::Mat Camera_read();
// 对局收尾时释放相机句柄与采集缓冲。
void Camera_close();
} // namespace scara
