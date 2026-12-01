// 连续三帧归格一致，才把盘面交给对局。
#include "geometry.hpp"
#include "capture.hpp"

namespace scara
{
//---------实盘确认区---------
// 用标定和原图裁剪点连续取图。三帧一致时写入 cells 并返回 true，读图、推理或确认失败返回 false。
bool Vision_readBoard(const Geometry &board, cv::Point cropOrigin, Board &cells)
{
    // 标定格点和裁剪起点都来自这一分辨率，核盘只接受同样大小的图。
    const cv::Size imageSize(ImageWidth, ImageHeight);

    // 相机常开，先读走等待期间可能积在采集缓冲中的一帧。
    Camera_read();

    // 保存上一张有效盘面和连续相同次数，用于排除瞬时识别跳变。
    Board last{};
    int sameFrames = 0;
    // 棋子偏位或盘面仍在变化时继续取图，最多核对六十帧。
    for (int count = 0; count < 60; ++count)
    {
        // 每轮从相机读一张新的原图，检查尺寸和 8 位三通道 BGR 布局。
        cv::Mat source = Camera_read();
        bool calibratedSize = source.size() == imageSize;
        bool bgrImage = source.type() == CV_8UC3;
        if (!calibratedSize || !bgrImage)
            return false;

        // 按安装表裁出 640×640 并转 RGB，送入 NPU，裁剪起点供检测框还原原图。
        cv::Mat input = Vision_prepare(source, cropOrigin);
        std::vector<Detection> pieces;
        if (!Yolo_run(input, cropOrigin, pieces))
            return false;

        // 只有成功归格的盘面才能计入连续帧。
        Board frame;
        if (!Geometry_assign(board, pieces, frame))
        {
            // 无效归格会中断连续性，下一张有效盘面从头累计。
            sameFrames = 0;
            continue;
        }

        // 本帧与上一帧相同就续计，盘面变化则从当前这张开始计数。
        if (frame == last)
            ++sameFrames;
        else
            sameFrames = 1;

        // 连续三帧一致才发布数字盘面，避免一闪而过的识别结果推动棋局。
        last = frame;
        if (sameFrames == 3)
        {
            cells = frame;
            return true;
        }
    }
    // 在核盘预算内仍无法确认一致盘面，交由对局处理当前失败。
    return false;
}
} // namespace scara
