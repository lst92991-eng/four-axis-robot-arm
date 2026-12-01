// 交点按 (行,列) 索引，分别保留相机位置和基座位置。
#pragma once
#include "chess/chess.hpp"
#include "yolo.hpp"

namespace scara
{
//---------棋盘交点与间距区---------
// 保存一个印刷交点的相机位置和吸头位置，由示教与标定流程交付。
struct BoardPoint
{
    // 印刷交点在 1280 × 720 原图中的坐标，单位像素。
    cv::Point2d pixel;
    // 吸头对中时的平面位置，单位毫米。
    cv::Point2d xy;
};

// 供视觉归格、绘图与取放使用的固定棋盘坐标表和判定距离。
struct Geometry
{
    // 90 个固定交点，每格保存像素坐标和基座毫米。
    BoardPoint cell[Rows][Columns]{};
    // 行、列单格间距的平均值，单位像素/格。
    double gridStepPx = 0;
    // 允许棋子中心偏离交点的比例，单位为一格。
    double assignmentTolerance = 0.35;
};

//---------标定、归格与预览接口区---------
// 以红左、红右、黑左三个非共线角点为输入，返回 90 格像素与基座毫米坐标。采点有效性由安装入口检查。
Geometry Geometry_calibrate(BoardPoint redLeft, BoardPoint redRight, BoardPoint blackLeft);
// 用固定格表将原图检测框填入 cells。归格完成返回 true，无效检测、偏位或同格冲突返回 false，仅成功时使用盘面。
bool Geometry_assign(const Geometry &board, const std::vector<Detection> &pieces, Board &cells);
// 用已打开的相机、模型和原图裁剪起点核盘。连续三帧一致时写入 cells 并返回 true，读图、推理或确认失败返回 false。
bool Vision_readBoard(const Geometry &board, cv::Point cropOrigin, Board &cells);
// 用 board 的原图像素坐标标出 90 个交点和行列号，返回绘制完成的原图副本。
cv::Mat Geometry_draw(const cv::Mat &source, const Geometry &board);
} // namespace scara
