// 三点生成交点，本帧棋子按最近的交点归格。
#include "geometry.hpp"
#include "capture.hpp"
#include <opencv2/imgproc.hpp>
#include <cmath>
#include <limits>

namespace scara
{
//---------三点标定区---------
Geometry Geometry_calibrate(BoardPoint redLeft, BoardPoint redRight, BoardPoint blackLeft)
{
    Geometry board;

    // 红左 (9,0) 到红右 (9,8) 跨 8 列，黑左 (0,0) 到红左跨 9 行。
    int rowCount = Rows - 1;
    int columnCount = Columns - 1;
    cv::Point2d rowSpanPx = redLeft.pixel - blackLeft.pixel;
    cv::Point2d columnSpanPx = redRight.pixel - redLeft.pixel;
    cv::Point2d rowStepPx = rowSpanPx / rowCount;
    cv::Point2d columnStepPx = columnSpanPx / columnCount;

    // 原图中横竖间距略有不同，归格用两者平均值作为一格。
    double rowLengthPx = std::hypot(rowStepPx.x, rowStepPx.y);
    double columnLengthPx = std::hypot(columnStepPx.x, columnStepPx.y);
    board.gridStepPx = (rowLengthPx + columnLengthPx) / 2.0;

    // 同一组行列也生成机械臂的基座毫米坐标。
    cv::Point2d rowSpanMm = redLeft.xy - blackLeft.xy;
    cv::Point2d columnSpanMm = redRight.xy - redLeft.xy;
    cv::Point2d rowStepMm = rowSpanMm / rowCount;
    cv::Point2d columnStepMm = columnSpanMm / columnCount;

    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            cv::Point2d rowOffsetPx = row * rowStepPx;
            cv::Point2d columnOffsetPx = col * columnStepPx;
            cv::Point2d pixelOffset = rowOffsetPx + columnOffsetPx;

            cv::Point2d rowOffsetMm = row * rowStepMm;
            cv::Point2d columnOffsetMm = col * columnStepMm;
            cv::Point2d baseOffset = rowOffsetMm + columnOffsetMm;

            BoardPoint &point = board.cell[row][col];
            point.pixel = blackLeft.pixel + pixelOffset;
            point.xy = blackLeft.xy + baseOffset;
        }
    }
    return board;
}

//---------棋子归格区---------
bool Geometry_assign(const Geometry &board, const std::vector<Detection> &pieces, Board &cells)
{
    // 用本帧检测重新填盘，每个未检出的格子先记为空格。
    for (auto &row : cells)
    {
        row.fill('.');
    }

    // 两个距离同用原图像素。外侧留出余量，防止把盘内偏位当弃子。
    double discardDistancePx = 0.85 * board.gridStepPx;
    double tolerancePx = board.assignmentTolerance * board.gridStepPx;
    const cv::Rect2d image(0, 0, ImageWidth, ImageHeight);

    for (const Detection &piece : pieces)
    {
        // 先核对模型类别、置信度和检测框中心。
        const cv::Rect2d &box = piece.bbox;
        double halfWidthPx = box.width / 2.0;
        double halfHeightPx = box.height / 2.0;
        double centerXPx = box.x + halfWidthPx;
        double centerYPx = box.y + halfHeightPx;
        cv::Point2d center(centerXPx, centerYPx);

        bool knownClass = piece.classId >= 0 && piece.classId < YoloClasses;
        bool validScore = piece.confidence >= 0.5 && piece.confidence <= 1.0;
        bool hasBoxArea = !box.empty();
        bool centerInImage = image.contains(center);
        bool visibleBox = hasBoxArea && centerInImage;
        if (!knownClass || !validScore || !visibleBox)
            return false;

        // 逐格比较棋子中心与已标定交点的像素距离。
        int bestRow = 0;
        int bestCol = 0;
        double minDistPx = std::numeric_limits<double>::infinity();

        for (int row = 0; row < Rows; ++row)
        {
            for (int col = 0; col < Columns; ++col)
            {
                const cv::Point2d &pixel = board.cell[row][col].pixel;
                double deltaXPx = center.x - pixel.x;
                double deltaYPx = center.y - pixel.y;
                double distancePx = std::hypot(deltaXPx, deltaYPx);
                if (distancePx < minDistPx)
                {
                    minDistPx = distancePx;
                    bestRow = row;
                    bestCol = col;
                }
            }
        }

        // 距棋盘足够远的是弃子，较近但没有放正的棋子使本帧无效。
        if (minDistPx > discardDistancePx)
            continue;

        if (minDistPx > tolerancePx)
            return false;

        // 一个交点只能有一枚棋子。
        char &square = cells[bestRow][bestCol];
        if (square != '.')
            return false;

        square = PieceSymbols[piece.classId];
    }
    return true;
}

//---------格点预览区---------
cv::Mat Geometry_draw(const cv::Mat &source, const Geometry &board)
{
    // 在原图的副本上画交点和数字行列。
    cv::Mat image = source.clone();
    const cv::Scalar dotColor(0, 255, 255);
    const cv::Scalar labelColor(0, 0, 255);
    const cv::Point2d labelOffsetPx(4, -4);

    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            cv::Point2d pixel = board.cell[row][col].pixel;
            cv::Point2d labelPixel = pixel + labelOffsetPx;
            std::string label = cv::format("%d,%d", row, col);
            cv::circle(image, pixel, 3, dotColor, -1);
            cv::putText(image, label, labelPixel, cv::FONT_HERSHEY_SIMPLEX, 0.32, labelColor, 1, cv::LINE_AA);
        }
    }
    return image;
}
} // namespace scara
