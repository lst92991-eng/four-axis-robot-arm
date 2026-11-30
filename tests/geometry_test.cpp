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
Geometry fixture(cv::Point2d offset = {})
{
    return Geometry_calibrate({{100,600},cv::Point2d{10,60} + offset}, {{900,600},cv::Point2d{90,60} + offset},
                              {{100,60},cv::Point2d{10,6} + offset});
}
void targetTests()
{
    auto geometry=fixture();
    for(int row=0;row<Rows;++row)
        for(int column=0;column<Columns;++column)
        {
            cv::Point2d actual = geometry.cell[row][column].xy;
            check(cv::norm(actual-cv::Point2d(10+10*column,60-6*(9-row)))<1e-9,"Wrong physical target");
        }
    auto shifted=fixture({2,-2});
    check(cv::norm(shifted.cell[5][3].xy-cv::Point2d(42,34))<1e-9,
          "Moved board failed to update targets");
    cv::Mat source(720,1280,CV_8UC3,cv::Scalar(0)), image;
    image = Geometry_draw(source,geometry);
    check(image.size()==source.size() && cv::norm(image,source)>0,"Grid overlay missing");
    check(cv::norm(source)==0,"Drawing changed the source image");
}
void observationTests()
{
    auto geometry=fixture();
    cv::Point2d center = geometry.cell[4][3].pixel + cv::Point2d(5,-3);
    cv::Point2d fixedTarget = geometry.cell[4][3].xy;
    Detection piece{12,.9,{center.x-12,center.y-12,24,24}};
    auto result = Geometry_assign(geometry, {piece});
    check(result.valid && result.cells[4][3]=='C' && result.cells[0][0]=='.', "Single frame assignment failed");
    check(geometry.cell[4][3].xy == fixedTarget, "Off-center piece changed the fixed target");
    result = Geometry_assign(geometry, {piece,piece});
    check(!result.valid && result.cells[4][3]=='?', "Duplicate detection accepted");
    result = Geometry_assign(geometry, {piece}, false);
    check(!result.valid && result.cells[4][3]=='?', "Occlusion exposed a usable observation");
    piece.bbox.x += 48;
    check(!Geometry_assign(geometry, {piece}).valid, "Off-grid center accepted");
    // 盘内偏位仍拒绝，只有配置的同侧盘外棋子不参与核盘。
    check(!Geometry_assign(geometry, {piece}, true, {1,0}).valid, "Discard filter hid a board error");
    check(Geometry_boardSide({Columns - 0.5, 4}) == cv::Point{}, "Board edge was accepted as a discard point");
    auto besideBoard = geometry.cell[4][Columns - 1].pixel + geometry.columnStep.pixel;
    Detection discarded{12, .9, {besideBoard.x - 12, besideBoard.y - 12, 24, 24}};
    check(Geometry_assign(geometry, {discarded}, true, {1,0}).valid, "Taught discard side blocks board confirmation");
    check(!Geometry_assign(geometry, {discarded}, true, {-1,0}).valid, "Untaught side was ignored");
    result = Geometry_assign(geometry, {});
    check(result.valid && result.cells[4][3]=='.', "Empty board retained stale pieces");
}
}
int main()
{
    try
    {
        targetTests(); observationTests();
        std::cout<<"PASS "<<count<<" geometry checks; no hardware linked.\n";
        return 0;
    }
    catch(const std::exception &e)
    {
        std::cerr<<"FAIL after "<<count<<" checks: "<<e.what()<<'\n';
        return 1;
    }
}
