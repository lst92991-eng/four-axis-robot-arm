// 封装 90 格棋盘的四点透视标定、最近邻归格与格点预览，并提供连续三帧核盘流程。
#pragma once
#include "capture.hpp"
#include "chess/chess.hpp"
#include "yolo.hpp"

namespace scara
{
//---------棋盘几何类---------
class BoardGeometry
{
public:
    // 以红左 (9,0)、红右 (9,8)、黑左 (0,0)、黑右 (0,8) 四个印刷角点像素生成 90 格透视坐标表。
    bool calibrate(cv::Point2d redLeft, cv::Point2d redRight,
                   cv::Point2d blackLeft, cv::Point2d blackRight);
    // 读取指定行列交点的原图像素坐标。
    cv::Point2d at(int row, int col) const;
    // 用标定格表将原图检测框归入 cells，偏位、越界或同格冲突返回 false。
    bool assign(const std::vector<Detection> &pieces, Board &cells) const;
    // 交付预览用的棋盘范围内检测。盘边偏位仍留给归格检查。
    std::vector<Detection> previewPieces(const std::vector<Detection> &pieces) const;
    // 在原图副本上标出 90 个交点和行列号并返回。
    cv::Mat draw(const cv::Mat &source) const;

private:
    struct GridMatch
    {
        int row;
        int col;
        double distancePx;
    };

    // 找到最近交点。未标定或超过盘外距离时，返回行号 -1。
    GridMatch nearestCell(cv::Point2d center) const;

    // 90 个交点在 1280 × 720 原图中的像素坐标。
    cv::Point2d pixels_[Rows][Columns]{};
    // 四条边单格像素间距的平均值，单位像素/格。
    double gridStepPx_ = 0;
    // 允许棋子中心偏离交点的比例，单位为一格。
    double assignmentTolerance_ = 0.35;
    // 四点透视标定是否已完成。
    bool calibrated_ = false;
};

//---------实盘核对流程---------
// 面向过程协调相机、检测器与几何格表，连续三帧归格一致时写入 cells 并返回 true。
bool Vision_readBoard(Camera &camera, YoloDetector &detector,
                      const BoardGeometry &board, cv::Point cropOrigin, Board &cells);
} // namespace scara
