// 三点生成交点，本帧棋子按最近的交点归格。
#include "geometry.hpp"
#include "capture.hpp"
#include <opencv2/imgproc.hpp>
#include <cmath>
#include <limits>

namespace scara
{
//---------三点标定区---------
// 以黑左为原点，沿三点给出的行列方向生成 90 格像素与基座毫米坐标。
// 黑左 (0,0) +
//             |  行方向向下，共 9 格
//             v  列方向向右，共 8 格
// 红左 (9,0) +---------------------->+ 红右 (9,8)
Geometry Geometry_calibrate(BoardPoint redLeft, BoardPoint redRight, BoardPoint blackLeft)
{
    Geometry board;

    // 10 行与 9 列指交点数量，首尾相隔的格数各少一。
    int rowCount = Rows - 1;
    int columnCount = Columns - 1;
    // 在原图上取黑左至红左和红左至红右的向量，分别定出行、列方向。
    cv::Point2d rowSpanPx = redLeft.pixel - blackLeft.pixel;
    cv::Point2d columnSpanPx = redRight.pixel - redLeft.pixel;
    // 用各自跨越的格数平分向量，得到每前进一格的像素位移。
    cv::Point2d rowStepPx = rowSpanPx / rowCount;
    cv::Point2d columnStepPx = columnSpanPx / columnCount;

    // 原图中横竖间距略有不同，归格用两者平均值作为一格。
    double rowLengthPx = std::hypot(rowStepPx.x, rowStepPx.y);
    double columnLengthPx = std::hypot(columnStepPx.x, columnStepPx.y);
    board.gridStepPx = (rowLengthPx + columnLengthPx) / 2.0;

    // 同一组行列也生成机械臂的基座毫米坐标。
    cv::Point2d rowSpanMm = redLeft.xy - blackLeft.xy;
    cv::Point2d columnSpanMm = redRight.xy - redLeft.xy;
    // 基座边向量也平分为单格位移，单位毫米/格，供取放目标使用。
    cv::Point2d rowStepMm = rowSpanMm / rowCount;
    cv::Point2d columnStepMm = columnSpanMm / columnCount;

    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            // 从黑左出发，走 row 个行步和 col 个列步，叠加成原图像素偏移。
            cv::Point2d rowOffsetPx = row * rowStepPx;
            cv::Point2d columnOffsetPx = col * columnStepPx;
            cv::Point2d pixelOffset = rowOffsetPx + columnOffsetPx;

            // 沿相同的两个格数叠加毫米偏移，得到吸头在基座平面的相对位移。
            cv::Point2d rowOffsetMm = row * rowStepMm;
            cv::Point2d columnOffsetMm = col * columnStepMm;
            cv::Point2d baseOffset = rowOffsetMm + columnOffsetMm;

            // 分别把偏移加回各自的黑左坐标，视觉和运动从同一行列查值。
            BoardPoint &point = board.cell[row][col];
            point.pixel = blackLeft.pixel + pixelOffset;
            point.xy = blackLeft.xy + baseOffset;
        }
    }
    return board;
}

//---------棋子归格区---------
// 输入标定格表和原图检测框，将本帧棋子归入 cells。有效返回 true，偏位、冲突或输入无效返回 false。
bool Geometry_assign(const Geometry &board, const std::vector<Detection> &pieces, Board &cells)
{
    // 用本帧检测重新填盘，每个未检出的格子先记为空格。
    for (auto &row : cells)
    {
        row.fill('.');
    }

    // 用平均格距把两道门槛换成像素。0.85 格用于忽略远处弃子，较小的容差用于检查棋子是否放正。
    double discardDistancePx = 0.85 * board.gridStepPx;
    double tolerancePx = board.assignmentTolerance * board.gridStepPx;
    // 原图的有效区域用于检查中心，图像的右边和下边界之外不能归格。
    const cv::Rect2d image(0, 0, ImageWidth, ImageHeight);

    for (const Detection &piece : pieces)
    {
        // 棋子按框中心对格，先求原图检测框的半宽、半高，单位像素。
        const cv::Rect2d &box = piece.bbox;
        double halfWidthPx = box.width / 2.0;
        double halfHeightPx = box.height / 2.0;
        // 在左上角上加半宽、半高，得到棋子中心的原图坐标。
        double centerXPx = box.x + halfWidthPx;
        double centerYPx = box.y + halfHeightPx;
        cv::Point2d center(centerXPx, centerYPx);

        // 类别须对应 14 个有效棋子编码，置信度须在 0.5～1.0 内。
        bool knownClass = piece.classId >= 0 && piece.classId < YoloClasses;
        bool validScore = piece.confidence >= 0.5 && piece.confidence <= 1.0;
        // 检测框须有面积，且中心仍在原图内，这两个条件共同表示可用的框。
        bool hasBoxArea = !box.empty();
        bool centerInImage = image.contains(center);
        bool visibleBox = hasBoxArea && centerInImage;
        // 任一条件不满足时，本帧不能作为对局确认的依据。
        if (!knownClass || !validScore || !visibleBox)
            return false;

        // 从无限远开始记录最近距离，接下来遍历全部 90 格。
        int bestRow = 0;
        int bestCol = 0;
        double minDistPx = std::numeric_limits<double>::infinity();

        for (int row = 0; row < Rows; ++row)
        {
            for (int col = 0; col < Columns; ++col)
            {
                // 用原图上的横纵像素差求欧氏距离，统一比较不同方向的偏移。
                const cv::Point2d &pixel = board.cell[row][col].pixel;
                double deltaXPx = center.x - pixel.x;
                double deltaYPx = center.y - pixel.y;
                double distancePx = std::hypot(deltaXPx, deltaYPx);
                // 发现更近的交点时，同时保存距离和对应的数字行列。
                if (distancePx < minDistPx)
                {
                    minDistPx = distancePx;
                    bestRow = row;
                    bestCol = col;
                }
            }
        }

        // 最近交点仍超过 0.85 格时，按盘外弃子处理，不写入棋盘。
        if (minDistPx > discardDistancePx)
            continue;

        // 仍在核盘范围却超出偏位容差时拒收，避免棋子被硬归到错误格。
        if (minDistPx > tolerancePx)
            return false;

        // 目标格已填棋子就拒收，避免用第二个检测覆盖第一个。
        char &square = cells[bestRow][bestCol];
        if (square != '.')
            return false;

        // 按模型的类别编号写入红黑棋子字符，供后续盘面差分。
        square = PieceSymbols[piece.classId];
    }
    return true;
}

//---------格点预览区---------
// 输入原图和标定格表，返回标有 90 个交点和数字行列的画面副本。
cv::Mat Geometry_draw(const cv::Mat &source, const Geometry &board)
{
    // 在原图的副本上画交点和数字行列。
    cv::Mat image = source.clone();
    // 点和标签用不同颜色，文字相对交点偏移几像素，留出中心位置。
    const cv::Scalar dotColor(0, 255, 255);
    const cv::Scalar labelColor(0, 0, 255);
    const cv::Point2d labelOffsetPx(4, -4);

    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            // 交点直接取标定像素，文字标注同一个格的行和列。
            cv::Point2d pixel = board.cell[row][col].pixel;
            cv::Point2d labelPixel = pixel + labelOffsetPx;
            std::string label = cv::format("%d,%d", row, col);
            // 黄点用于对实物交点，旁边的红字帮助核对方位和格号。
            cv::circle(image, pixel, 3, dotColor, -1);
            cv::putText(image, label, labelPixel, cv::FONT_HERSHEY_SIMPLEX, 0.32, labelColor, 1, cv::LINE_AA);
        }
    }
    return image;
}
} // namespace scara
