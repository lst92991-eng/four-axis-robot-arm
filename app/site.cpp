// 由现场读数建立关节换算，分别用四点透视与实物三点生成 90 格视觉像素和取放目标。
#include "site.hpp"
#include "third_party/site_toml/site_toml.hpp"
#include <cmath>
#include <limits>

namespace scara
{
//---------标定与格点生成区---------
// 由 path 读实测表并建立本机标定。仅全部通过时更新当前对象并返回 true。
bool SiteConfig::load(const std::string &path)
{
    // 一次读取原始实测值。配套读表器核对字段、单位与参数范围。
    RawSite raw;
    if (!Config_loadToml(path, raw))
        return false;

    // 用同一棋子的左右肘读数求 J3 伸直参考，必要时反算 J2 的机械角与驱动角比例。
    ArmModel calibratedArm = raw.arm;
    if (!calibratedArm.calibrate(raw.dualLeft, raw.dualRight))
        return false;

    // 四个印刷角点的原图像素经透视映射生成 90 格视觉坐标表。
    BoardGeometry calibratedBoard;
    if (!calibratedBoard.calibrate(raw.redLeft.pixel, raw.redRight.pixel,
                                   raw.blackLeft.pixel, raw.blackRight))
        return false;

    // 机械臂的基座毫米坐标由实物示教的红左、红右、黑左三个点单独正解计算。
    cv::Point2d redLeftMm = calibratedArm.forward(raw.redLeft.joints);
    cv::Point2d redRightMm = calibratedArm.forward(raw.redRight.joints);
    cv::Point2d blackLeftMm = calibratedArm.forward(raw.blackLeft.joints);

    // 黑左与红右的对角线中点就是棋盘中心，据此设定正前方与伸直换肘姿态。
    cv::Point2d diagonalMm = redRightMm - blackLeftMm;
    cv::Point2d centerMm = blackLeftMm + diagonalMm / 2.0;
    calibratedArm.setBoardCenter(centerMm);

    // 准备用基座毫米核对弃子净空，先量出从三个示教角点得到的两条棋盘边。
    cv::Point2d rowSpanMm = redLeftMm - blackLeftMm;
    cv::Point2d columnSpanMm = redRightMm - redLeftMm;
    // 两边叉积是平行四边形的有符号面积，单位平方毫米。零面积表示三点共线。
    double boardAreaMm2 = columnSpanMm.cross(rowSpanMm);
    if (!std::isfinite(boardAreaMm2) || boardAreaMm2 == 0)
        return false;

    // 基座边向量平分为单格毫米步长，横、竖半格之和作为弃子净空门槛。
    cv::Point2d rowStepVecMm = rowSpanMm / (Rows - 1);
    cv::Point2d columnStepVecMm = columnSpanMm / (Columns - 1);
    double rowStepMm = std::hypot(rowStepVecMm.x, rowStepVecMm.y);
    double columnStepMm = std::hypot(columnStepVecMm.x, columnStepVecMm.y);
    double discardClearanceMm = (rowStepMm + columnStepMm) / 2.0;

    // 将示教弃子姿态由驱动角正解成基座毫米，才能和棋盘交点量距离。
    cv::Point2d discardMm = calibratedArm.forward(raw.discard);
    if (!std::isfinite(discardMm.x) || !std::isfinite(discardMm.y))
        return false;

    // 从无限远开始记录最小距离，后续逐格缩小到最近的交点。
    double nearestDiscardMm = std::numeric_limits<double>::infinity();

    // 开局前按同一组棋盘行列扫完 90 格，单独生成基座毫米目标、量弃子净空并预求逆解。
    SiteConfig targets;
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            cv::Point2d pointMm = blackLeftMm + row * rowStepVecMm + col * columnStepVecMm;
            targets.cellsMm[row][col] = pointMm;

            cv::Point2d discardOffsetMm = discardMm - pointMm;
            double discardDistanceMm = std::hypot(discardOffsetMm.x, discardOffsetMm.y);
            // 只保留最靠近弃子位的距离，净空由最不利位置决定。
            if (discardDistanceMm < nearestDiscardMm)
                nearestDiscardMm = discardDistanceMm;

            // 有交点无法选出可达姿态时，停止交付整张取放表。
            if (!calibratedArm.inverse(pointMm, targets.cells[row][col]))
                return false;
        }
    }

    // 弃子位须离开整盘交点留出的净空，才能在这里断电。
    if (nearestDiscardMm <= discardClearanceMm)
        return false;

    // 净空和逆解均通过后，汇集已标定的模型、格表和示教姿态。
    targets.arm = calibratedArm;
    targets.board = calibratedBoard;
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
    *this = targets;
    return true;
}
} // namespace scara
