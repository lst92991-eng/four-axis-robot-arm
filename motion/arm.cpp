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
    if (!(arm.upperMm > 0 && arm.forearmMm > 0) || !std::isfinite(arm.upperMm + arm.forearmMm + arm.j3Ratio) ||
        arm.j3Ratio == 0)
        return false;
    arm.j3StraightDeg = (dualLeft.j3Deg + dualRight.j3Deg) / 2;
    double elbowLeft = (dualLeft.j3Deg - arm.j3StraightDeg) * arm.j3Ratio * Radians;
    double shoulderDelta = (dualRight.j2Deg - dualLeft.j2Deg) * Radians;
    if (!(std::abs(elbowLeft) > 0 && std::abs(elbowLeft) < CV_PI) || !std::isfinite(shoulderDelta))
        return false;
    if (arm.j2Ratio == 0)
    {
        if (shoulderDelta == 0) return false;
        double bias = std::atan2(arm.forearmMm * std::sin(elbowLeft),
                                 arm.upperMm + arm.forearmMm * std::cos(elbowLeft));
        arm.j2Ratio = 2 * bias / shoulderDelta;
    }
    arm.preferredSign = elbowLeft > 0 ? 1 : -1;
    return std::isfinite(arm.j2Ratio) && arm.j2Ratio != 0;
}
//---------关节角与末端位置区---------
cv::Point2d Arm_forward(const ArmModel &arm, JointTarget joints)
{
    double shoulder = joints.j2Deg * arm.j2Ratio * Radians;
    double elbow = (joints.j3Deg - arm.j3StraightDeg) * arm.j3Ratio * Radians;
    return {arm.upperMm * std::cos(shoulder) + arm.forearmMm * std::cos(shoulder + elbow),
            arm.upperMm * std::sin(shoulder) + arm.forearmMm * std::sin(shoulder + elbow)};
}
bool Arm_inverse(const ArmModel &arm, cv::Point2d xy, JointTarget &joints)
{
    double a = arm.upperMm, b = arm.forearmMm;
    double cosine = (xy.dot(xy) - a * a - b * b) / (2 * a * b);
    // 伸直点给浮点计算留出舍入余量。
    if (!(cosine >= -1.000000001 && cosine <= 1.000000001) || xy.dot(xy) < 1e-12) return false;
    double magnitude = std::acos(std::clamp(cosine, -1.0, 1.0));
    for (int sign : {arm.preferredSign, -arm.preferredSign})
    {
        double elbow = sign * magnitude;
        double shoulder = std::atan2(xy.y, xy.x) -
                          std::atan2(b * std::sin(elbow), a + b * std::cos(elbow));
        double offset = std::remainder(shoulder - arm.forwardRad, 2 * CV_PI);
        if (std::abs(offset) > CV_PI / 2) continue;
        shoulder = arm.forwardRad + offset;
        joints = {shoulder / (arm.j2Ratio * Radians), arm.j3StraightDeg + elbow / (arm.j3Ratio * Radians)};
        return true;
    }
    return false;
}
}
