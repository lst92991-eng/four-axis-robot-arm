// 由现场读数建立关节换算，再生成全部 90 个格点目标。
#include "site.hpp"
#include "third_party/site_toml/site_toml.hpp"
#include <cmath>
#include <limits>

namespace scara
{
//---------标定与格点生成区---------
// 由 path 读实测表并建立本机标定。仅全部通过时交付 site 并返回 true，安装数据或运动目标无效时返回 false。
bool Site_load(const std::string &path, SiteConfig &site)
{
    // 一次读取原始实测值。配套读表器核对字段、单位与参数范围。
    RawSite raw;
    if (!Config_loadToml(path, raw))
        return false;

    // 用同一棋子的左右肘读数求 J3 伸直参考，必要时反算 J2 的机械角与驱动角比例。
    ArmModel arm = raw.arm;
    if (!Arm_calibrate(arm, raw.dualLeft, raw.dualRight))
        return false;

    // 红左是行方向终点与列方向起点。配对原图像素和正解后的基座毫米。
    BoardPoint redLeft;
    redLeft.pixel = raw.redLeft.pixel;
    redLeft.xy = Arm_forward(arm, raw.redLeft.joints);

    // 红右和红左相隔 8 列，确定棋盘在两个坐标系中的列方向。
    BoardPoint redRight;
    redRight.pixel = raw.redRight.pixel;
    redRight.xy = Arm_forward(arm, raw.redRight.joints);

    // 黑左作为 (0,0) 原点，与红左相隔 9 行。
    BoardPoint blackLeft;
    blackLeft.pixel = raw.blackLeft.pixel;
    blackLeft.xy = Arm_forward(arm, raw.blackLeft.joints);

    // 三点建系后，同一组行列既能查相机像素，也能查取放目标毫米。
    Geometry board = Geometry_calibrate(redLeft, redRight, blackLeft);

    // 黑左与红右的对角线中点就是棋盘中心，坐标以基座毫米表示。
    cv::Point2d diagonalMm = redRight.xy - blackLeft.xy;
    cv::Point2d halfDiagonalMm = diagonalMm / 2.0;
    cv::Point2d centerMm = blackLeft.xy + halfDiagonalMm;
    // 从基座指向中心的方位角为正前方，换成机械角度后再换回 J2 驱动角。
    arm.forwardRad = std::atan2(centerMm.y, centerMm.x);
    double forwardDeg = arm.forwardRad * 180.0 / CV_PI;
    arm.transferPose.j2Deg = forwardDeg / arm.j2Ratio;
    // J3 取伸直读数，两臂沿这个方向伸展，作为换肘过渡。
    arm.transferPose.j3Deg = arm.j3StraightDeg;

    // 准备用基座毫米核对弃子净空，先量出从三个角点得到的两条棋盘边。
    cv::Point2d rowSpanMm = redLeft.xy - blackLeft.xy;
    cv::Point2d columnSpanMm = redRight.xy - redLeft.xy;
    // 两边叉积是平行四边形的有符号面积，单位平方毫米。零面积表示三点共线。
    double boardAreaMm2 = columnSpanMm.cross(rowSpanMm);
    bool finiteArea = std::isfinite(boardAreaMm2);
    if (!finiteArea || boardAreaMm2 == 0)
        return false;

    // 两条实测边的向量长度以毫米计，用各自跨过的格数换算单格距离。
    double rowLengthMm = std::hypot(rowSpanMm.x, rowSpanMm.y);
    double columnLengthMm = std::hypot(columnSpanMm.x, columnSpanMm.y);
    double rowStepMm = rowLengthMm / (Rows - 1);
    double columnStepMm = columnLengthMm / (Columns - 1);
    // 横、竖半格之和是盘内点到最近交点的保守上界，作为弃子净空门槛。
    double discardClearanceMm = (rowStepMm + columnStepMm) / 2.0;

    // 将示教弃子姿态由驱动角正解成基座毫米，才能和棋盘交点量距离。
    cv::Point2d discardMm = Arm_forward(arm, raw.discard);
    bool finiteDiscardX = std::isfinite(discardMm.x);
    bool finiteDiscardY = std::isfinite(discardMm.y);
    // 只有 X、Y 都有有效数值，后续的弃子净空比较才有意义。
    if (!finiteDiscardX || !finiteDiscardY)
        return false;

    // 从无限远开始记录最小距离，后续逐格缩小到最近的交点。
    double nearestDiscardMm = std::numeric_limits<double>::infinity();

    // 开局前扫完 90 格，同时量弃子净空并预求各格逆解。
    SiteConfig targets;
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            // 同一毫米坐标用于计算弃子距离和生成该格的目标角。
            cv::Point2d pointMm = board.cell[row][col].xy;
            cv::Point2d discardOffsetMm = discardMm - pointMm;
            double discardDistanceMm = std::hypot(discardOffsetMm.x, discardOffsetMm.y);
            // 只保留最靠近弃子位的距离，净空由最不利位置决定。
            if (discardDistanceMm < nearestDiscardMm)
                nearestDiscardMm = discardDistanceMm;

            // 有交点无法选出可达姿态时，停止交付整张取放表。
            if (!Arm_inverse(arm, pointMm, targets.cells[row][col]))
                return false;
        }
    }

    // 弃子位须离开整盘交点留出的净空，才能在这里断电。
    if (nearestDiscardMm <= discardClearanceMm)
        return false;

    // 净空和逆解均通过后，汇集已标定的模型、格表和示教姿态。
    targets.arm = arm;
    targets.board = board;
    targets.observe = raw.observe;
    targets.discard = raw.discard;
    // 取放用高度和速度，识别用同一安装表的原图裁剪位置。
    targets.heights = raw.heights;
    targets.speed = raw.speed;
    targets.crop = raw.crop;
    // 初始行棋方、玩家执色和引擎等级用于建立对局。
    targets.redToMove = raw.redToMove;
    targets.humanRed = raw.humanRed;
    targets.skillLevel = raw.skillLevel;
    // 交付引擎的毫秒预算和目录，再把完整配置一次性交给调用方。
    targets.thinkMs = raw.thinkMs;
    targets.engineDir = raw.engineDir;
    site = targets;
    return true;
}
} // namespace scara
