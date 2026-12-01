// 双肘标定建立驱动角、机械角和基座毫米的对应关系。
#include "arm.hpp"
#include <algorithm>
#include <cmath>

namespace scara
{
//---------角度换算常量区---------
// 机械角由度转为弧度时用这个比例，三角函数均接收弧度。
constexpr double RadiansPerDegree = CV_PI / 180.0;

//---------参数与双肘标定区---------
void ArmModel::configure(double upperMm, double forearmMm, double j3Ratio, double j2Ratio)
{
    upperMm_ = upperMm;
    forearmMm_ = forearmMm;
    j3Ratio_ = j3Ratio;
    j2Ratio_ = j2Ratio;
}

// 同一交点的两组驱动角用于标定伸直参考、J2 比值和优先肘形。标定成立返回 true。
//          + 左肘
//        /   \  两段连杆
// 基座 O - - - * 同一交点，两种肘形沿基座到交点的连线对称。
//        \   /
//          + 右肘，J3 伸直读数在两个驱动读数的中点。
bool ArmModel::calibrate(JointTarget dualLeft, JointTarget dualRight)
{
    // 两根连杆须有正长度，J3 的带符号传动比须可供角度换算。
    bool validLengths = upperMm_ > 0 && forearmMm_ > 0;
    if (!validLengths || j3Ratio_ == 0)
        return false;

    // 两种肘形对准同一点时，肘角相反，驱动角中点就是伸直读数。
    j3StraightDeg_ = (dualLeft.j3Deg + dualRight.j3Deg) / 2.0;
    // 左肘驱动读数减去伸直参考，再乘传动比，得到带方向的机械弯曲角。
    double leftFromStraightDeg = dualLeft.j3Deg - j3StraightDeg_;
    double elbowLeftDeg = leftFromStraightDeg * j3Ratio_;
    // 完全伸直或折到 180° 都失去有效的双肘标定姿态，弯曲大小须在两者之间。
    double elbowMagnitudeDeg = std::abs(elbowLeftDeg);
    bool validElbow = elbowMagnitudeDeg > 0 && elbowMagnitudeDeg < 180.0;
    if (!validElbow)
        return false;

    // 安装表留空时从双肘数据拟合。预先给定的 J2 比值留给最后校验。
    if (j2Ratio_ == 0)
    {
        // 两次对中的大臂驱动角差，单位度。
        double shoulderDeltaDeg = dualRight.j2Deg - dualLeft.j2Deg;
        if (shoulderDeltaDeg == 0)
            return false;

        // 等长两臂围成菱形，大臂机械角差等于左肘弯曲角。
        if (upperMm_ == forearmMm_)
        {
            j2Ratio_ = elbowLeftDeg / shoulderDeltaDeg;
        }
        else
        {
            // 两臂不等长时用三角函数求偏角，先从左侧肘角得到投影系数。
            double elbowLeftRad = elbowLeftDeg * RadiansPerDegree;
            double elbowCosine = std::cos(elbowLeftRad);
            double elbowSine = std::sin(elbowLeftRad);
            // 以大臂为局部前向，合成末端的前向和侧向毫米位移。
            double forwardMm = upperMm_ + forearmMm_ * elbowCosine;
            double sideMm = forearmMm_ * elbowSine;
            // 末端合成方向相对大臂偏转一个角度，两种肘形对称，J2 机械角差为其两倍。
            double biasRad = std::atan2(sideMm, forwardMm);
            double shoulderSweepRad = 2.0 * biasRad;
            double shoulderSweepDeg = shoulderSweepRad / RadiansPerDegree;
            // 两侧机械角差除以驱动角差，得到带转向的 J2 比值。
            j2Ratio_ = shoulderSweepDeg / shoulderDeltaDeg;
        }
    }

    // 优先试教学采点一侧的肘形。
    preferredSign_ = elbowLeftDeg < 0 ? -1 : 1;

    // 标定结果须是有限非零的比值，逆解才能把机械角除回驱动角。
    bool finiteRatio = std::isfinite(j2Ratio_);
    return finiteRatio && j2Ratio_ != 0;
}

void ArmModel::setForwardDirection(double forwardRad)
{
    forwardRad_ = forwardRad;
    if (j2Ratio_ != 0)
    {
        double forwardDeg = forwardRad_ / RadiansPerDegree;
        transferPose_.j2Deg = forwardDeg / j2Ratio_;
        transferPose_.j3Deg = j3StraightDeg_;
    }
}

void ArmModel::setBoardCenter(cv::Point2d centerMm)
{
    setForwardDirection(std::atan2(centerMm.y, centerMm.x));
}

//---------正运动学区---------
// 以 J2、J3 驱动角为输入，返回吸头相对基座的 X、Y 毫米坐标。
cv::Point2d ArmModel::forward(JointTarget joints) const
{
    // J2 换算为相对基座正 X 的大臂机械角，J3 先减伸直零点得到相对大臂的弯曲角。
    double shoulderDeg = joints.j2Deg * j2Ratio_;
    double fromStraightDeg = joints.j3Deg - j3StraightDeg_;
    double elbowDeg = fromStraightDeg * j3Ratio_;
    // 两个机械角都转成弧度。相加后得到小臂相对基座的绝对方向。
    double shoulderRad = shoulderDeg * RadiansPerDegree;
    double elbowRad = elbowDeg * RadiansPerDegree;
    double forearmRad = shoulderRad + elbowRad;

    // 先将大臂按其绝对方向投影到基座 X、Y，单位毫米。
    double upperXMm = upperMm_ * std::cos(shoulderRad);
    double upperYMm = upperMm_ * std::sin(shoulderRad);
    // 小臂也按自己的绝对方向投影，表示从肘点到吸头的位移。
    double forearmXMm = forearmMm_ * std::cos(forearmRad);
    double forearmYMm = forearmMm_ * std::sin(forearmRad);
    // 从基座到肘点再到吸头，两段投影分别相加得到末端位置。
    double xMm = upperXMm + forearmXMm;
    double yMm = upperYMm + forearmYMm;
    return {xMm, yMm};
}

//---------逆运动学与选肘区---------
// 用基座毫米目标和棋盘方向试算两种肘形，选解成功写入 joints 并返回 true，无法选解返回 false。
//                 + 肘点 --- 小臂 --- * 目标 (X,Y)
//                / 大臂
// 基座 O --------> 棋盘中心 (forwardRad_)
// 大臂方向须在正前方左右各 90° 内。
bool ArmModel::inverse(cv::Point2d xy, JointTarget &joints) const
{
    // 棋盘方向来自 atan2，必须在 [-π,π] 内，后面才能从已知方位折算角差。
    bool knownDirection = forwardRad_ >= -CV_PI && forwardRad_ <= CV_PI;
    if (!knownDirection)
        return false;

    // 连杆长度和目标到基座的直线距离使用同一毫米尺度。
    double distanceMm = std::hypot(xy.x, xy.y);

    // 最短半径是两臂长度差，最长半径是长度和。目标在基座原点时还缺少平面方向。
    double nearestMm = std::abs(upperMm_ - forearmMm_);
    double farthestMm = upperMm_ + forearmMm_;
    bool inReach = distanceMm >= nearestMm && distanceMm <= farthestMm;
    if (!inReach || distanceMm == 0)
        return false;

    // 工作半径与两臂组成三角形，先计算三条边的平方，单位平方毫米。
    double distanceSq = distanceMm * distanceMm;
    double upperSq = upperMm_ * upperMm_;
    double forearmSq = forearmMm_ * forearmMm_;
    // 按余弦定理整理为两臂伸直时肘角为零的形式。
    double cosineNumerator = distanceSq - upperSq - forearmSq;
    double cosineDenominator = 2.0 * upperMm_ * forearmMm_;
    double cosine = cosineNumerator / cosineDenominator;
    // 端点附近的浮点误差可能把余弦推过 [-1,1]，先限幅再取 acos。
    double boundedCosine = std::clamp(cosine, -1.0, 1.0);
    double magnitudeRad = std::acos(boundedCosine);
    // 目标点相对基座的方位角，后面还要减去连杆组合的偏角。
    double targetRad = std::atan2(xy.y, xy.x);

    // 先试采点侧。每种肘形都要求大臂在棋盘正前方半平面。
    int otherSign = -preferredSign_;
    for (int sign : {preferredSign_, otherSign})
    {
        // 两种肘形只改变弯曲方向，先把小臂投影到以大臂为前向的坐标系。
        double elbowRad = sign * magnitudeRad;
        double forwardMm = upperMm_ + forearmMm_ * std::cos(elbowRad);
        double sideMm = forearmMm_ * std::sin(elbowRad);
        // 连杆组合的侧向偏角从目标方位中扣除，剩下大臂的绝对方向。
        double biasRad = std::atan2(sideMm, forwardMm);
        double shoulderRad = targetRad - biasRad;

        // 以棋盘正前方为基准，把角差折到 [-π,π]，跨过 ±π 的方向也能直接比较。
        double offset = shoulderRad - forwardRad_;
        while (offset < -CV_PI)
            offset += 2.0 * CV_PI;
        while (offset > CV_PI)
            offset -= 2.0 * CV_PI;

        // 大臂超出正前方的 ±90° 就试另一侧，限制选肘范围。
        if (std::abs(offset) > CV_PI / 2.0)
            continue;

        // 选定肘形后还原大臂绝对方向，再用角度表示两轴的机械旋转。
        shoulderRad = forwardRad_ + offset;
        double shoulderDeg = shoulderRad / RadiansPerDegree;
        double elbowDeg = elbowRad / RadiansPerDegree;
        // J2 用比值直接换回驱动角，J3 换算后加回伸直读数。
        double fromStraightDeg = elbowDeg / j3Ratio_;
        joints.j2Deg = shoulderDeg / j2Ratio_;
        joints.j3Deg = j3StraightDeg_ + fromStraightDeg;
        return true;
    }
    // 两侧都超出选解范围时，安装入口不能为这个格点交付目标。
    return false;
}
} // namespace scara
