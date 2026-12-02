// 四点透视映射生成 90 格交点像素，本帧棋子按最近的交点归格。
#include "geometry.hpp"
#include <opencv2/imgproc.hpp>
#include <cmath>
#include <limits>
#include <vector>

namespace scara
{
//---------四点透视标定区---------
static bool isFinitePoint(cv::Point2d point)
{
    return std::isfinite(point.x) && std::isfinite(point.y);
}

// 按棋盘外周顺序检查四个角点是否围成非退化的严格凸四边形。
static bool isConvexQuad(const cv::Point2d quad[4])
{
    double firstCross = 0;
    for (int i = 0; i < 4; ++i)
    {
        if (!isFinitePoint(quad[i]))
            return false;
        const cv::Point2d edgeA = quad[(i + 1) % 4] - quad[i];
        const cv::Point2d edgeB = quad[(i + 2) % 4] - quad[(i + 1) % 4];
        const double cross = edgeA.cross(edgeB);
        if (!std::isfinite(cross) || std::abs(cross) < 1e-6)
            return false;
        if (i == 0)
            firstCross = cross;
        else if ((cross > 0) != (firstCross > 0))
            return false;
    }
    return true;
}

// 由四个印刷角点建立从棋盘 (列, 行) 到原图像素的 3×3 透视变换矩阵，映射全部 90 个交点。
// 黑左 (0,0) +---------------------->+ 黑右 (0,8)
//             |  行方向 0 -> 9        |
//             v  列方向 0 -> 8        v
// 红左 (9,0) +---------------------->+ 红右 (9,8)
bool BoardGeometry::calibrate(cv::Point2d redLeft, cv::Point2d redRight,
                              cv::Point2d blackLeft, cv::Point2d blackRight)
{
    calibrated_ = false;
    const cv::Point2d perimeter[4] = {blackLeft, blackRight, redRight, redLeft};
    if (!isConvexQuad(perimeter))
        return false;

    // 建立 8 个线性方程求解 3×3 透视变换矩阵（h22 = 1），双精度直接映射 (列, 行) -> (u, v)。
    const cv::Point2d boardCorners[4] = {
        {0.0, static_cast<double>(Rows - 1)},
        {static_cast<double>(Columns - 1), static_cast<double>(Rows - 1)},
        {0.0, 0.0},
        {static_cast<double>(Columns - 1), 0.0},
    };
    const cv::Point2d imageCorners[4] = {redLeft, redRight, blackLeft, blackRight};

    cv::Mat system(8, 8, CV_64F, cv::Scalar(0));
    cv::Mat rhs(8, 1, CV_64F);
    for (int i = 0; i < 4; ++i)
    {
        const double x = boardCorners[i].x;
        const double y = boardCorners[i].y;
        const double u = imageCorners[i].x;
        const double v = imageCorners[i].y;

        double *even = system.ptr<double>(2 * i);
        even[0] = x;
        even[1] = y;
        even[2] = 1.0;
        even[6] = -x * u;
        even[7] = -y * u;
        rhs.at<double>(2 * i, 0) = u;

        double *odd = system.ptr<double>(2 * i + 1);
        odd[3] = x;
        odd[4] = y;
        odd[5] = 1.0;
        odd[6] = -x * v;
        odd[7] = -y * v;
        rhs.at<double>(2 * i + 1, 0) = v;
    }

    cv::Mat coeff;
    if (!cv::solve(system, rhs, coeff, cv::DECOMP_LU))
        return false;

    const double h00 = coeff.at<double>(0, 0);
    const double h01 = coeff.at<double>(1, 0);
    const double h02 = coeff.at<double>(2, 0);
    const double h10 = coeff.at<double>(3, 0);
    const double h11 = coeff.at<double>(4, 0);
    const double h12 = coeff.at<double>(5, 0);
    const double h20 = coeff.at<double>(6, 0);
    const double h21 = coeff.at<double>(7, 0);

    // 综合左右两条行边与红黑两条列边的单格像素长度，得到全盘平均格距。
    const double leftRowSpanPx = std::hypot(redLeft.x - blackLeft.x, redLeft.y - blackLeft.y);
    const double rightRowSpanPx = std::hypot(redRight.x - blackRight.x, redRight.y - blackRight.y);
    const double redColSpanPx = std::hypot(redRight.x - redLeft.x, redRight.y - redLeft.y);
    const double blackColSpanPx = std::hypot(blackRight.x - blackLeft.x, blackRight.y - blackLeft.y);
    const double rowStepPx = (leftRowSpanPx + rightRowSpanPx) / (2.0 * (Rows - 1));
    const double colStepPx = (redColSpanPx + blackColSpanPx) / (2.0 * (Columns - 1));
    const double meanStepPx = (rowStepPx + colStepPx) / 2.0;
    if (!std::isfinite(meanStepPx) || meanStepPx <= 0)
        return false;

    cv::Point2d mapped[Rows][Columns]{};
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            const double x = static_cast<double>(col);
            const double y = static_cast<double>(row);
            const double denom = h20 * x + h21 * y + 1.0;
            if (!std::isfinite(denom) || std::abs(denom) < 1e-9)
                return false;
            const cv::Point2d pixel((h00 * x + h01 * y + h02) / denom,
                                    (h10 * x + h11 * y + h12) / denom);
            if (!isFinitePoint(pixel))
                return false;
            mapped[row][col] = pixel;
        }
    }

    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            pixels_[row][col] = mapped[row][col];
        }
    }

    gridStepPx_ = meanStepPx;
    calibrated_ = true;
    return true;
}

cv::Point2d BoardGeometry::at(int row, int col) const
{
    return pixels_[row][col];
}

//---------检测框与最近交点区---------
static cv::Point2d boxCenter(const cv::Rect2d &box)
{
    const double halfWidthPx = box.width / 2.0;
    const double halfHeightPx = box.height / 2.0;
    return {box.x + halfWidthPx, box.y + halfHeightPx};
}

static bool validDetection(const Detection &piece, cv::Point2d center)
{
    const cv::Rect2d image(0, 0, Camera::Width, Camera::Height);
    const bool knownClass = piece.classId >= 0 && piece.classId < YoloDetector::ClassCount;
    const bool validScore = piece.confidence >= 0.5 && piece.confidence <= 1.0;
    return knownClass && validScore && !piece.bbox.empty() && image.contains(center);
}

BoardGeometry::GridMatch BoardGeometry::nearestCell(cv::Point2d center) const
{
    if (!calibrated_)
        return {-1, 0, std::numeric_limits<double>::infinity()};

    GridMatch best{0, 0, std::numeric_limits<double>::infinity()};
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            const cv::Point2d &pixel = pixels_[row][col];
            const double deltaXPx = center.x - pixel.x;
            const double deltaYPx = center.y - pixel.y;
            const double distancePx = std::hypot(deltaXPx, deltaYPx);
            if (distancePx < best.distancePx)
                best = {row, col, distancePx};
        }
    }

    // 预览和归格共用这条盘外距离线，单位像素。
    const double discardDistancePx = 0.85 * gridStepPx_;
    if (best.distancePx > discardDistancePx)
        best.row = -1;
    return best;
}

std::vector<Detection> BoardGeometry::previewPieces(const std::vector<Detection> &pieces) const
{
    std::vector<Detection> visible;
    if (!calibrated_)
        return visible;

    visible.reserve(pieces.size());
    for (const Detection &piece : pieces)
    {
        const cv::Point2d center = boxCenter(piece.bbox);
        if (validDetection(piece, center) && nearestCell(center).row >= 0)
            visible.push_back(piece);
    }
    return visible;
}

//---------棋子归格区---------
// 用内部标定格表将原图检测框归入 cells。有效返回 true，偏位、冲突或输入无效返回 false。
bool BoardGeometry::assign(const std::vector<Detection> &pieces, Board &cells) const
{
    if (!calibrated_)
        return false;

    // 用本帧检测重新填盘，每个未检出的格子先记为空格。
    for (auto &row : cells)
    {
        row.fill('.');
    }

    const double tolerancePx = assignmentTolerance_ * gridStepPx_;
    for (const Detection &piece : pieces)
    {
        const cv::Point2d center = boxCenter(piece.bbox);
        if (!validDetection(piece, center))
            return false;

        const GridMatch match = nearestCell(center);
        if (match.row < 0)
            continue;

        // 棋子偏位或落在已被占用的交点，本帧等待重新核对。
        if (match.distancePx > tolerancePx)
            return false;

        char &square = cells[match.row][match.col];
        if (square != '.')
            return false;

        square = PieceSymbols[piece.classId];
    }
    return true;
}

//---------格点预览区---------
// 输入原图，返回标有 90 个交点和数字行列的画面副本。
cv::Mat BoardGeometry::draw(const cv::Mat &source) const
{
    // 在原图的副本上画交点和数字行列。
    cv::Mat image = source.clone();
    if (!calibrated_)
        return image;

    // 点和标签用不同颜色，文字相对交点偏移几像素，留出中心位置。
    const cv::Scalar dotColor(0, 255, 255);
    const cv::Scalar labelColor(0, 0, 255);
    const cv::Point2d labelOffsetPx(4, -4);

    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            // 交点直接取标定像素，文字标注同一个格的行和列。
            cv::Point2d pixel = pixels_[row][col];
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
