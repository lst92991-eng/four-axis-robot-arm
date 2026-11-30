// 交点按 (行,列) 索引，分别保留相机位置和基座位置。
#pragma once
#include "chess/chess.hpp"
#include "yolo.hpp"

namespace scara
{
//---------棋盘交点与间距区---------
struct BoardPoint
{
    // 印刷交点在 1280 × 720 原图中的坐标，单位像素。
    cv::Point2d pixel;
    // 吸头对中时的平面位置，单位毫米。
    cv::Point2d xy;
};

struct Geometry
{
    // 90 个固定交点，每格保存像素坐标和基座毫米。
    BoardPoint cell[Rows][Columns]{};
    // 行、列单格像素间距的平均值。
    double gridStepPx = 0;
    // 允许棋子中心偏离交点的比例，单位为一格。
    double assignmentTolerance = 0.35;
};

//---------标定、归格与预览接口区---------
Geometry Geometry_calibrate(BoardPoint redLeft, BoardPoint redRight, BoardPoint blackLeft);
bool Geometry_assign(const Geometry &board, const std::vector<Detection> &pieces, Board &cells);
bool Vision_readBoard(const Geometry &board, cv::Point cropOrigin, Board &cells);
cv::Mat Geometry_draw(const cv::Mat &source, const Geometry &board);
} // namespace scara
