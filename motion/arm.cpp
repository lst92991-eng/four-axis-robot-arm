// 双肘标定建立驱动角、机械角和基座毫米的对应关系。
#include "arm.hpp"
#include <algorithm>
#include <cmath>

namespace scara
{
constexpr double RadiansPerDegree = CV_PI / 180.0;

//---------双肘标定区---------
bool Arm_calibrate(ArmModel &arm, JointTarget dualLeft, JointTarget dualRight)
{
    bool validLengths = arm.upperMm > 0 && arm.forearmMm > 0;
    if (!validLengths || arm.j3Ratio == 0)
        return false;

    // 两种肘形对准同一点时，肘角相反，驱动角中点就是伸直读数。
    arm.j3StraightDeg = (dualLeft.j3Deg + dualRight.j3Deg) / 2.0;
    double leftFromStraightDeg = dualLeft.j3Deg - arm.j3StraightDeg;
    double elbowLeftDeg = leftFromStraightDeg * arm.j3Ratio;
    double elbowMagnitudeDeg = std::abs(elbowLeftDeg);
    bool validElbow = elbowMagnitudeDeg > 0 && elbowMagnitudeDeg < 180.0;
    if (!validElbow)
        return false;

    if (arm.j2Ratio == 0)
    {
        // 两次对中的大臂驱动角差，单位度。
        double shoulderDeltaDeg = dualRight.j2Deg - dualLeft.j2Deg;
        if (shoulderDeltaDeg == 0)
            return false;

        // 等长两臂围成菱形，大臂机械角差等于左肘弯曲角。
        if (arm.upperMm == arm.forearmMm)
        {
            arm.j2Ratio = elbowLeftDeg / shoulderDeltaDeg;
        }
        else
        {
            // 两臂不等长时，算连杆合成方向相对大臂的夹角。
            double elbowLeftRad = elbowLeftDeg * RadiansPerDegree;
            double elbowCosine = std::cos(elbowLeftRad);
            double elbowSine = std::sin(elbowLeftRad);
            double forwardMm = arm.upperMm + arm.forearmMm * elbowCosine;
            double sideMm = arm.forearmMm * elbowSine;
            double biasRad = std::atan2(sideMm, forwardMm);
            double shoulderSweepRad = 2.0 * biasRad;
            double shoulderSweepDeg = shoulderSweepRad / RadiansPerDegree;
            arm.j2Ratio = shoulderSweepDeg / shoulderDeltaDeg;
        }
    }

    // 优先试教学采点一侧的肘形。
    arm.preferredSign = 1;
    if (elbowLeftDeg < 0)
        arm.preferredSign = -1;

    bool finiteRatio = std::isfinite(arm.j2Ratio);
    return finiteRatio && arm.j2Ratio != 0;
}

//---------正运动学区---------
cv::Point2d Arm_forward(const ArmModel &arm, JointTarget joints)
{
    // J2 从基座正 X 轴起算，J3 从两臂伸直起算。
    double shoulderDeg = joints.j2Deg * arm.j2Ratio;
    double fromStraightDeg = joints.j3Deg - arm.j3StraightDeg;
    double elbowDeg = fromStraightDeg * arm.j3Ratio;
    double shoulderRad = shoulderDeg * RadiansPerDegree;
    double elbowRad = elbowDeg * RadiansPerDegree;
    double forearmRad = shoulderRad + elbowRad;

    // 两根连杆分别在基座 X、Y 方向投影，单位毫米。
    double upperXMm = arm.upperMm * std::cos(shoulderRad);
    double upperYMm = arm.upperMm * std::sin(shoulderRad);
    double forearmXMm = arm.forearmMm * std::cos(forearmRad);
    double forearmYMm = arm.forearmMm * std::sin(forearmRad);
    double xMm = upperXMm + forearmXMm;
    double yMm = upperYMm + forearmYMm;
    return {xMm, yMm};
}

//---------逆运动学与选肘区---------
bool Arm_inverse(const ArmModel &arm, cv::Point2d xy, JointTarget &joints)
{
    // 棋盘方向来自 atan2，限定在一圈内才能用下面的循环折角。
    bool knownDirection = arm.forwardRad >= -CV_PI && arm.forwardRad <= CV_PI;
    if (!knownDirection)
        return false;

    double upperMm = arm.upperMm;
    double forearmMm = arm.forearmMm;
    double distanceMm = std::hypot(xy.x, xy.y);

    // 太近不能折到目标，太远即使两臂伸直也够不到。
    double nearestMm = std::abs(upperMm - forearmMm);
    double farthestMm = upperMm + forearmMm;
    bool inReach = distanceMm >= nearestMm && distanceMm <= farthestMm;
    if (!inReach || distanceMm == 0)
        return false;

    // 用连杆和目标距离的余弦关系算出肘角的大小。
    double distanceSq = distanceMm * distanceMm;
    double upperSq = upperMm * upperMm;
    double forearmSq = forearmMm * forearmMm;
    double cosineNumerator = distanceSq - upperSq - forearmSq;
    double cosineDenominator = 2.0 * upperMm * forearmMm;
    double cosine = cosineNumerator / cosineDenominator;
    double boundedCosine = std::clamp(cosine, -1.0, 1.0);
    double magnitudeRad = std::acos(boundedCosine);
    double targetRad = std::atan2(xy.y, xy.x);

    // 先试采点侧。每种肘形都要求大臂在棋盘正前方半平面。
    int otherSign = -arm.preferredSign;
    for (int sign : {arm.preferredSign, otherSign})
    {
        double elbowRad = sign * magnitudeRad;
        double forwardMm = upperMm + forearmMm * std::cos(elbowRad);
        double sideMm = forearmMm * std::sin(elbowRad);
        double biasRad = std::atan2(sideMm, forwardMm);
        double shoulderRad = targetRad - biasRad;

        // 将偏离正前方的角度折回一圈内，再检查左右各 90 度。
        double offset = shoulderRad - arm.forwardRad;
        while (offset < -CV_PI)
            offset += 2.0 * CV_PI;
        while (offset > CV_PI)
            offset -= 2.0 * CV_PI;

        if (std::abs(offset) > CV_PI / 2.0)
            continue;

        // 选定肘形后，把机械角换回两块驱动板使用的角度。
        shoulderRad = arm.forwardRad + offset;
        double shoulderDeg = shoulderRad / RadiansPerDegree;
        double elbowDeg = elbowRad / RadiansPerDegree;
        double fromStraightDeg = elbowDeg / arm.j3Ratio;
        joints.j2Deg = shoulderDeg / arm.j2Ratio;
        joints.j3Deg = arm.j3StraightDeg + fromStraightDeg;
        return true;
    }
    return false;
}
} // namespace scara
