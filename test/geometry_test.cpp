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
BoardGeometry fixture(cv::Point2d offset = {})
{
    BoardGeometry geometry;
    geometry.calibrate({{100, 600}, cv::Point2d{10, 60} + offset},
                       {{900, 600}, cv::Point2d{90, 60} + offset},
                       {{100, 60}, cv::Point2d{10, 6} + offset});
    return geometry;
}
void targetTests()
{
    auto geometry = fixture();
    for (int row = 0; row < Rows; ++row)
        for (int column = 0; column < Columns; ++column)
        {
            cv::Point2d actual = geometry.at(row, column).xy;
            check(cv::norm(actual - cv::Point2d(10 + 10 * column, 60 - 6 * (9 - row))) < 1e-9, "Wrong physical target");
        }
    auto shifted = fixture({2, -2});
    check(cv::norm(shifted.at(5, 3).xy - cv::Point2d(42, 34)) < 1e-9,
          "Moved board failed to update targets");
    cv::Mat source(720, 1280, CV_8UC3, cv::Scalar(0));
    cv::Mat image = geometry.draw(source);
    check(image.size() == source.size() && cv::norm(image, source) > 0, "Grid overlay missing");
    check(cv::norm(source) == 0, "Drawing changed the source image");
}
void observationTests()
{
    auto geometry = fixture();
    cv::Point2d center = geometry.at(4, 3).pixel + cv::Point2d(5, -3);
    cv::Point2d fixedTarget = geometry.at(4, 3).xy;
    Detection piece{12, .9, {center.x - 12, center.y - 12, 24, 24}};
    Board cells;
    check(geometry.assign({piece}, cells) && cells[4][3] == 'C' && cells[0][0] == '.',
          "Single frame assignment failed");
    check(geometry.at(4, 3).xy == fixedTarget, "Off-center piece changed the fixed target");
    check(!geometry.assign({piece, piece}, cells), "Duplicate detection accepted");

    piece.bbox.x += 48;
    check(!geometry.assign({piece}, cells), "Off-grid center accepted");
    cv::Point2d besideBoard = geometry.at(4, 8).pixel + cv::Point2d(125, 0);
    Detection discarded{12, .9, {besideBoard.x - 12, besideBoard.y - 12, 24, 24}};
    check(geometry.assign({discarded}, cells) && cells[4][8] == '.', "Discard blocked confirmation");
    discarded.bbox.x -= 73;
    check(!geometry.assign({discarded}, cells), "Near-edge offset was treated as a discard");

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
        targetTests();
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
