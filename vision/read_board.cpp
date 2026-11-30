// 连续三帧归格一致，才把盘面交给对局。
#include "geometry.hpp"
#include "capture.hpp"

namespace scara
{
//---------实盘确认区---------
bool Vision_readBoard(const Geometry &board, cv::Point cropOrigin, Board &cells)
{
    const cv::Size imageSize(ImageWidth, ImageHeight);

    // 相机常开，先读走等待期间可能积在采集缓冲中的一帧。
    Camera_read();

    Board last{};
    int sameFrames = 0;
    // 棋子偏位或盘面仍在变化时继续取图，最多核对六十帧。
    for (int count = 0; count < 60; ++count)
    {
        cv::Mat source = Camera_read();
        bool calibratedSize = source.size() == imageSize;
        bool bgrImage = source.type() == CV_8UC3;
        if (!calibratedSize || !bgrImage)
            return false;

        cv::Mat input = Vision_prepare(source, cropOrigin);
        std::vector<Detection> pieces;
        if (!Yolo_run(input, cropOrigin, pieces))
            return false;

        // 只有成功归格的盘面才能计入连续帧。
        Board frame;
        if (!Geometry_assign(board, pieces, frame))
        {
            sameFrames = 0;
            continue;
        }

        if (frame == last)
            ++sameFrames;
        else
            sameFrames = 1;

        last = frame;
        if (sameFrames == 3)
        {
            cells = frame;
            return true;
        }
    }
    return false;
}
} // namespace scara
