// 封装 YOLO 棋子检测器的模型规格、图像预处理、预览绘制与 NPU 推理生命周期。
#pragma once
#include <opencv2/core.hpp>
#include <string>
#include <vector>

namespace scara
{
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

//---------棋子检测类---------
class YoloDetector
{
public:
    // 方形模型输入的边长，单位像素。
    static constexpr int InputSize = 640;
    // 红黑双方各 7 种棋子，共 14 个识别类别。
    static constexpr int ClassCount = 14;

    // 析构时自动释放已绑定的张量内存和 NPU 模型上下文。
    ~YoloDetector();

    // 从 modelPath 加载模型并绑定张量，全部就绪返回 true，失败自动回收已申请资源。
    bool open(std::string modelPath);
    // 输入 640×640 RGB 图及原图裁剪起点，推理成功将原图像素下的棋子写入 pieces。
    bool run(const cv::Mat &rgb640, cv::Point origin, std::vector<Detection> &pieces);
    // 显式释放输入输出张量与 RKNN 模型上下文。
    void close();

    // 从 1280×720 的 8 位 BGR 原图裁出 640×640 并转换为 RGB 输入图。
    static cv::Mat prepare(const cv::Mat &bgr, cv::Point origin);
    // 按原图像素坐标在 image 上就地绘制棋框、中文棋名和置信度。
    static void draw(cv::Mat &image, const std::vector<Detection> &pieces);

private:
    // 隐藏底层 RKNN 会话与张量缓冲细节，使非板端环境无需依赖 rknn_api.h。
    struct State;
    State *state_ = nullptr;
};
} // namespace scara
