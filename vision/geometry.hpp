// 封装 90 格棋盘的三点标定、最近邻归格与格点预览，并提供连续三帧核盘流程。
#pragma once
#include "capture.hpp"
#include "chess/chess.hpp"
#include "yolo.hpp"

namespace scara
{
//---------棋盘交点区---------
// 保存一个印刷交点的相机位置和吸头位置，由示教与标定流程交付。
struct BoardPoint
{
    // 印刷交点在 1280 × 720 原图中的坐标，单位像素。
    cv::Point2d pixel;
    // 吸头对中时的平面位置，单位毫米。
    cv::Point2d xy;
};

//---------棋盘几何类---------
class BoardGeometry
{
public:
    // 以红左、红右、黑左三个非共线角点生成 90 格像素与基座毫米坐标。
    void calibrate(BoardPoint redLeft, BoardPoint redRight, BoardPoint blackLeft);
    // 读取指定行列交点的相机像素与基座毫米坐标。
    const BoardPoint &at(int row, int col) const;
    // 用标定格表将原图检测框归入 cells，偏位、越界或同格冲突返回 false。
    bool assign(const std::vector<Detection> &pieces, Board &cells) const;
    // 在原图副本上标出 90 个交点和行列号并返回。
    cv::Mat draw(const cv::Mat &source) const;

private:
    // 90 个固定交点，每格保存像素坐标和基座毫米。
    BoardPoint cells_[Rows][Columns]{};
    // 行、列单格间距的平均值，单位像素/格。
    double gridStepPx_ = 0;
    // 允许棋子中心偏离交点的比例，单位为一格。
    double assignmentTolerance_ = 0.35;
};

//---------实盘核对流程---------
// 面向过程协调相机、检测器与几何格表，连续三帧归格一致时写入 cells 并返回 true。
bool Vision_readBoard(Camera &camera, YoloDetector &detector,
                      const BoardGeometry &board, cv::Point cropOrigin, Board &cells);
} // namespace scara
