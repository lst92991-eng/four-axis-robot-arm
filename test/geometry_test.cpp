#include "vision/geometry.hpp"
#include <iostream>
#include <stdexcept>

using namespace scara;
namespace
{
int count = 0;
void check(bool value, const char *message)
{
    ++count;
    if (!value) throw std::runtime_error(message);
}

BoardGeometry fixture()
{
    BoardGeometry geometry;
    check(geometry.calibrate({100, 600}, {900, 600}, {100, 60}, {900, 60}),
          "Rectangular four-corner calibration failed");
    return geometry;
}

cv::Point2d projectTrueHomography(int row, int col)
{
    // 构造一个模拟相机斜拍的真实透视变换：黑方底线比红方底线略窄且带倾斜。
    const double c = static_cast<double>(col);
    const double r = static_cast<double>(row);
    const double w = 1.0 + 0.004 * c - 0.012 * r;
    const double u = (1030.0 - 56.0 * r - 0.2 * c) / w;
    const double v = (600.0 + 1.2 * r - 59.5 * c) / w;
    return {u, v};
}

void perspectiveAndValidationTests()
{
    BoardGeometry uncalibrated;
    Board cells;
    check(!uncalibrated.assign({}, cells), "Uncalibrated geometry accepted assignment");
    check(uncalibrated.previewPieces({{12, .9, {200, 200, 24, 24}}}).empty(),
          "Uncalibrated geometry returned preview pieces");

    auto geometry = fixture();
    for (int row = 0; row < Rows; ++row)
        for (int column = 0; column < Columns; ++column)
        {
            cv::Point2d actual = geometry.at(row, column);
            cv::Point2d expected(100 + 100 * column, 60 + 60 * row);
            check(cv::norm(actual - expected) < 1e-4, "Wrong rectangular grid pixel");
        }

    cv::Mat source(720, 1280, CV_8UC3, cv::Scalar(0));
    cv::Mat image = geometry.draw(source);
    check(image.size() == source.size() && cv::norm(image, source) > 0, "Grid overlay missing");
    check(cv::norm(source) == 0, "Drawing changed the source image");

    // 四点透视映射应精确还原任意平面射影下的全部 90 个交点（含未参与标定的内部格点）。
    BoardGeometry tilted;
    check(tilted.calibrate(projectTrueHomography(9, 0), projectTrueHomography(9, 8),
                           projectTrueHomography(0, 0), projectTrueHomography(0, 8)),
          "Perspective four-corner calibration failed");
    for (int row = 0; row < Rows; ++row)
        for (int column = 0; column < Columns; ++column)
        {
            check(cv::norm(tilted.at(row, column) - projectTrueHomography(row, column)) < 1e-3,
                  "Perspective interior grid point mismatch");
        }

    // 共线、蝴蝶结交叉顺序与凹四边形均应被拒绝。
    BoardGeometry invalid;
    check(!invalid.calibrate({100, 600}, {500, 600}, {900, 600}, {900, 60}), "Collinear corners accepted");
    check(!invalid.calibrate({100, 600}, {900, 600}, {900, 60}, {100, 60}), "Crossed corner order accepted");
    check(!invalid.calibrate({100, 600}, {900, 600}, {100, 60}, {350, 420}), "Concave quad accepted");
}

void observationTests()
{
    auto geometry = fixture();
    cv::Point2d center = geometry.at(4, 3) + cv::Point2d(5, -3);
    cv::Point2d fixedPixel = geometry.at(4, 3);
    Detection piece{12, .9, {center.x - 12, center.y - 12, 24, 24}};
    Board cells;
    check(geometry.assign({piece}, cells) && cells[4][3] == 'C' && cells[0][0] == '.',
          "Single frame assignment failed");
    check(geometry.at(4, 3) == fixedPixel, "Off-center piece changed the calibrated pixel");
    check(!geometry.assign({piece, piece}, cells), "Duplicate detection accepted");

    piece.bbox.x += 48;
    check(!geometry.assign({piece}, cells), "Off-grid center accepted");
    cv::Point2d besideBoard = geometry.at(4, 8) + cv::Point2d(125, 0);
    Detection discarded{12, .9, {besideBoard.x - 12, besideBoard.y - 12, 24, 24}};
    check(geometry.assign({discarded}, cells) && cells[4][8] == '.', "Discard blocked confirmation");
    const auto visible = geometry.previewPieces({piece, discarded});
    check(visible.size() == 1 && visible[0].bbox == piece.bbox,
          "Preview kept a discard or removed a near-board detection");
    discarded.bbox.x -= 73;
    check(!geometry.assign({discarded}, cells), "Near-edge offset was treated as a discard");
    check(geometry.previewPieces({discarded}).size() == 1, "Preview hid a near-edge offset");

    piece.classId = -1;
    check(!geometry.assign({piece}, cells), "Unknown class accepted");
    piece.classId = 12;
    piece.confidence = .49;
    check(!geometry.assign({piece}, cells), "Low confidence accepted");
    piece.confidence = .9;
    piece.bbox.x = 1280;
    check(!geometry.assign({piece}, cells), "Center outside camera image accepted");
    check(geometry.assign({}, cells) && cells[4][3] == '.', "Empty board retained stale pieces");
}
}

int main()
{
    try
    {
        perspectiveAndValidationTests();
        observationTests();
        std::cout << "PASS " << count << " geometry checks; no hardware linked.\n";
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAIL after " << count << " checks: " << e.what() << '\n';
        return 1;
    }
}
