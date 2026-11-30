// 由双肘同点读数建立电机角、机械角和基座毫米的对应。
#include "arm.hpp"
#include <algorithm>
#include <cmath>

namespace scara
{
constexpr double Radians = CV_PI / 180.0;

//---------双肘标定区---------
bool Arm_calibrate(ArmModel &arm, JointTarget dualLeft, JointTarget dualRight)
{
    if (!(arm.upperMm > 0 && arm.forearmMm > 0) || arm.j3Ratio == 0) return false;

    // 在同一个末端点，左右肘角大小相等、符号相反。
    arm.j3StraightDeg = (dualLeft.j3Deg + dualRight.j3Deg) / 2;
    double elbowLeft = (dualLeft.j3Deg - arm.j3StraightDeg) * arm.j3Ratio * Radians;
    double elbowMagnitude = std::abs(elbowLeft);
    if (!(elbowMagnitude > 0 && elbowMagnitude < CV_PI)) return false;

    if (arm.j2Ratio == 0)
    {
        // 双肘的大臂机械角差除以 J2 的驱动读数差。
        double shoulderDelta = (dualRight.j2Deg - dualLeft.j2Deg) * Radians;
        if (shoulderDelta == 0) return false;
        double bias = std::atan2(arm.forearmMm * std::sin(elbowLeft),
                                 arm.upperMm + arm.forearmMm * std::cos(elbowLeft));
        arm.j2Ratio = 2 * bias / shoulderDelta;
    }

    arm.preferredSign = elbowLeft > 0 ? 1 : -1;
    return std::isfinite(arm.j2Ratio) && arm.j2Ratio != 0;
}

//---------正运动学区---------
cv::Point2d Arm_forward(const ArmModel &arm, JointTarget joints)
{
    // 大臂相对基座，小臂相对大臂。两者先换成弧度。
    double shoulder = joints.j2Deg * arm.j2Ratio * Radians;
    double elbow = (joints.j3Deg - arm.j3StraightDeg) * arm.j3Ratio * Radians;
    return {arm.upperMm * std::cos(shoulder) + arm.forearmMm * std::cos(shoulder + elbow),
            arm.upperMm * std::sin(shoulder) + arm.forearmMm * std::sin(shoulder + elbow)};
}

//---------逆运动学与选肘区---------
bool Arm_inverse(const ArmModel &arm, cv::Point2d xy, JointTarget &joints)
{
    double upper = arm.upperMm, forearm = arm.forearmMm;
    double distance = std::hypot(xy.x, xy.y);
    // 目标到基座的距离介于两臂长度差与长度和之间。
    if (!(distance >= std::abs(upper - forearm) && distance <= upper + forearm) || distance == 0)
        return false;

    double cosine = (distance * distance - upper * upper - forearm * forearm) / (2 * upper * forearm);
    double magnitude = std::acos(std::clamp(cosine, -1.0, 1.0));

    // 先试标定侧的肘形，要求大臂位于棋盘前方半平面。
    for (int sign : {arm.preferredSign, -arm.preferredSign})
    {
        double elbow = sign * magnitude;
        double shoulder = std::atan2(xy.y, xy.x) -
                          std::atan2(forearm * std::sin(elbow), upper + forearm * std::cos(elbow));
        double offset = std::remainder(shoulder - arm.forwardRad, 2 * CV_PI);
        if (std::abs(offset) > CV_PI / 2) continue;

        shoulder = arm.forwardRad + offset;
        joints = {shoulder / (arm.j2Ratio * Radians), arm.j3StraightDeg + elbow / (arm.j3Ratio * Radians)};
        return true;
    }
    return false;
}
} // namespace scara
