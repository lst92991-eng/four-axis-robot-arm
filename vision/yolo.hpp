// 约定模型规格、识别结果、图像预处理和 NPU 调用接口。
#pragma once
#include <opencv2/core.hpp>
#include <string>
#include <vector>

namespace scara
{
//---------模型参数区---------
// 方形模型输入的边长，单位像素。
constexpr int YoloSize = 640;
// 红黑双方各 7 种棋子，共 14 个识别类别。
constexpr int YoloClasses = 14;
//---------识别数据区---------
// 保存单个棋子的检测结果，供棋盘归格和画面绘制使用。
struct Detection
{
    // 类别编号 0～6 为黑方，7～13 为红方，顺序与模型一致。
    int classId = -1;
    // 目标分数乘以最高类别分数，得到该框的最终置信度。
    double confidence = 0;
    // 检测框的左上角与宽高，以原图像素表示。
    cv::Rect2d bbox;
};

//---------图像处理接口区---------
// 输入 1280×720 的 8 位 BGR 图及原图裁剪起点，返回供模型使用的 640×640 RGB 图。
cv::Mat Vision_prepare(const cv::Mat &bgr, cv::Point origin);
// 按 pieces 的原图像素坐标在 image 上绘制棋框、棋名和分数，画面就地更新。
void Vision_draw(cv::Mat &image, const std::vector<Detection> &pieces);

//---------NPU 接口区---------
// 从 modelPath 加载模型并绑定张量。全部就绪返回 true，失败返回 false，绑定失败会释放已申请资源。
bool Yolo_open(std::string modelPath);
// 输入 RGB 模型图及原图裁剪起点。推理成功时将原图像素下的棋子列表写入 pieces 并返回 true，推理失败返回 false。
bool Yolo_run(const cv::Mat &rgb640, cv::Point origin, std::vector<Detection> &pieces);
// 先释放已分配的输入输出张量，再关闭 RKNN 模型上下文。
void Yolo_close();
} // namespace scara
