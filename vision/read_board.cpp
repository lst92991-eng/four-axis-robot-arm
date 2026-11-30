// 连续读相同的有效盘面，再交给对局。
#include "geometry.hpp"
#include "capture.hpp"
namespace scara
{
bool Vision_readBoard(const Geometry &board, cv::Point cropOrigin, Board &cells, cv::Point discardSide)
{
    // 安装表已校验裁剪起点。下面只核对实际采集的图像。
    Board last{};
    int same = 0;
    // 连续归格不一致时，最多读六十帧，随后报告核盘失败。
    for (int count = 0; count < 60; ++count)
    {
        cv::Mat source = Camera_read();
        if (source.size() != cv::Size(ImageWidth, ImageHeight) || source.type() != CV_8UC3)
            return false;

        cv::Mat input = Vision_prepare(source, cropOrigin);
        std::vector<Detection> pieces;
        if (!Yolo_run(input, cropOrigin, pieces)) return false;

        BoardObservation frame = Geometry_assign(board, pieces, true, discardSide);
        if (!frame.valid)
        {
            same = 0;
            continue;
        }
        same = frame.cells == last ? same + 1 : 1;
        last = frame.cells;
        if (same == 3) { cells = last; return true; }
    }
    return false;
}

} // namespace scara
