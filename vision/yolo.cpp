// 裁出模型需要的 RGB 输入图，并在预览画面上标注棋子。
#include "yolo.hpp"
#include <opencv2/imgproc.hpp>
#include <algorithm>

namespace scara
{
//---------图像预处理区---------
// 输入标定分辨率的 BGR 图和原图裁剪起点，返回模型需要的方形 RGB 图。
cv::Mat YoloDetector::prepare(const cv::Mat &bgr, cv::Point origin)
{
    // 以原图像素指定左上角，按固定的 640×640 输入尺寸裁出棋盘。
    cv::Size inputSize(InputSize, InputSize);
    cv::Rect crop(origin, inputSize);
    cv::Mat cropped = bgr(crop);
    // 单独生成 RGB 输入，匹配模型的通道顺序，原图仍可用于预览。
    cv::Mat rgb;
    cv::cvtColor(cropped, rgb, cv::COLOR_BGR2RGB);
    return rgb;
}

//---------识别绘制区---------
// 输入画面、预定左上角、标签像素高度和底色。绘制后返回实际左上角供文字布局。
// topLeft --> +----------------------+
//             |                      |  height
//             +----------------------+
//             <------- 90 px ------->
static cv::Point drawLabelBox(cv::Mat &image, cv::Point topLeft, int height, const cv::Scalar &color)
{
    // 一行棋名和得分共用 90 像素宽的底色。
    const int width = 90;

    // 标签右边超出画面时，把它向左挪到刚好能放下的位置。
    if (topLeft.x + width > image.cols)
        topLeft.x = image.cols - width;
    // 左上角的横坐标最小为 0，对应画面的左边缘。
    topLeft.x = std::max(topLeft.x, 0);
    // 标签伸出画面顶部时，把它移到第 0 行。
    topLeft.y = std::max(topLeft.y, 0);

    // 根据调整后的左上角和标签宽高确定矩形范围。
    cv::Size labelSize(width, height);
    cv::Rect labelBox(topLeft, labelSize);
    // 用棋子框的颜色填满这个矩形。
    cv::rectangle(image, labelBox, color, cv::FILLED);
    // 把实际左上角返回给调用者，后面从这里往内留白再写字。
    return topLeft;
}

// 按原图检测框在 image 上就地画出棋子所属一方、棋名和置信度。
void YoloDetector::draw(cv::Mat &image, const std::vector<Detection> &detections)
{
    // OpenCV 5 内置的中文字体。
    static cv::FontFace font("uni");
    // 名字按模型的类别编号排列，供预览直接取出相应棋名。
    static const char *const names[ClassCount] = {
        "黑将", "黑士", "黑象", "黑马", "黑车", "黑炮", "黑卒",
        "红帅", "红仕", "红相", "红马", "红车", "红炮", "红兵"
    };
    // 三个颜色按 OpenCV 的 BGR 通道排列，白色用于提高文字对比度。
    const cv::Scalar white = cv::Scalar::all(255);
    const cv::Scalar blackPieceColor(255, 180, 65);
    const cv::Scalar redPieceColor(65, 85, 245);
    for (const Detection &piece : detections)
    {
        // 解码已将棋子框还原到原图。绘制时使用整数像素。
        cv::Rect box(piece.bbox);
        // 黑方用蓝色框，红方用红色框。
        bool blackPiece = piece.classId < 7;
        cv::Scalar color = blackPiece ? blackPieceColor : redPieceColor;
        cv::rectangle(image, box, color, 2);

        // 顶部预留 24 像素标签高度。靠近上边缘时以调整后的标签位置为准。
        const int labelHeight = 24;
        cv::Point labelTopLeft(box.x, box.y - labelHeight);
        cv::Point labelPos = drawLabelBox(image, labelTopLeft, labelHeight, color);
        // 棋名和两位小数的置信度共享一条标签，文字从底色内侧开始。
        std::string label = cv::format("%s %.2f", names[piece.classId], piece.confidence);
        const cv::Point textInsetPx(2, 19);
        cv::Point textPositionPx = labelPos + textInsetPx;
        // 用内置字体按 18 像素绘制中文标签，便于从预览直接读出类别。
        cv::putText(image, label, textPositionPx, white, font, 18);
    }
}
} // namespace scara
