// 由现场读数建立关节换算，再生成全部 90 个格点目标。
#include "site.hpp"
#include "config/site_toml.hpp"
#include <cmath>
#include <limits>

namespace scara
{
//---------标定与格点生成区---------
bool Site_load(const std::string &path, SiteConfig &site)
{
    // 一次读取原始实测值。配套读表器核对字段、单位与参数范围。
    RawSite raw;
    if (!Config_loadToml(path, raw))
        return false;

    // 同一棋子由两种肘形对中，先用这两组读数标定关节。
    ArmModel arm = raw.arm;
    if (!Arm_calibrate(arm, raw.dualLeft, raw.dualRight))
        return false;

    // 每个印刷角点由原图像素和吸头对中的基座毫米组成。
    BoardPoint redLeft;
    redLeft.pixel = raw.redLeft.pixel;
    redLeft.xy = Arm_forward(arm, raw.redLeft.joints);

    BoardPoint redRight;
    redRight.pixel = raw.redRight.pixel;
    redRight.xy = Arm_forward(arm, raw.redRight.joints);

    BoardPoint blackLeft;
    blackLeft.pixel = raw.blackLeft.pixel;
    blackLeft.xy = Arm_forward(arm, raw.blackLeft.joints);

    Geometry board = Geometry_calibrate(redLeft, redRight, blackLeft);

    // 对角线中点给出棋盘正前方。该方向上两臂伸直，作为换肘过渡。
    cv::Point2d diagonalMm = redRight.xy - blackLeft.xy;
    cv::Point2d halfDiagonalMm = diagonalMm / 2.0;
    cv::Point2d centerMm = blackLeft.xy + halfDiagonalMm;
    arm.forwardRad = std::atan2(centerMm.y, centerMm.x);
    double forwardDeg = arm.forwardRad * 180.0 / CV_PI;
    arm.transferPose.j2Deg = forwardDeg / arm.j2Ratio;
    arm.transferPose.j3Deg = arm.j3StraightDeg;

    // 用基座毫米核对弃子净空。横、竖半格相加，是盘内点到最近交点的距离上界。
    cv::Point2d rowSpanMm = redLeft.xy - blackLeft.xy;
    cv::Point2d columnSpanMm = redRight.xy - redLeft.xy;
    double boardAreaMm2 = columnSpanMm.cross(rowSpanMm);
    bool finiteArea = std::isfinite(boardAreaMm2);
    if (!finiteArea || boardAreaMm2 == 0)
        return false;

    double rowLengthMm = std::hypot(rowSpanMm.x, rowSpanMm.y);
    double columnLengthMm = std::hypot(columnSpanMm.x, columnSpanMm.y);
    double rowStepMm = rowLengthMm / (Rows - 1);
    double columnStepMm = columnLengthMm / (Columns - 1);
    double discardClearanceMm = (rowStepMm + columnStepMm) / 2.0;

    cv::Point2d discardMm = Arm_forward(arm, raw.discard);
    bool finiteDiscardX = std::isfinite(discardMm.x);
    bool finiteDiscardY = std::isfinite(discardMm.y);
    if (!finiteDiscardX || !finiteDiscardY)
        return false;

    double nearestDiscardMm = std::numeric_limits<double>::infinity();

    // 在开局前逐格求逆解，任何不可达交点都要重新核对安装数据。
    SiteConfig targets;
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            cv::Point2d pointMm = board.cell[row][col].xy;
            cv::Point2d discardOffsetMm = discardMm - pointMm;
            double discardDistanceMm = std::hypot(discardOffsetMm.x, discardOffsetMm.y);
            if (discardDistanceMm < nearestDiscardMm)
                nearestDiscardMm = discardDistanceMm;

            if (!Arm_inverse(arm, pointMm, targets.cells[row][col]))
                return false;
        }
    }

    // 弃子位须离开整盘交点留出的净空，才能在这里断电。
    if (nearestDiscardMm <= discardClearanceMm)
        return false;

    targets.arm = arm;
    targets.board = board;
    targets.observe = raw.observe;
    targets.discard = raw.discard;
    targets.heights = raw.heights;
    targets.speed = raw.speed;
    targets.crop = raw.crop;
    targets.redToMove = raw.redToMove;
    targets.humanRed = raw.humanRed;
    targets.skillLevel = raw.skillLevel;
    targets.thinkMs = raw.thinkMs;
    targets.engineDir = raw.engineDir;
    site = targets;
    return true;
}
} // namespace scara
