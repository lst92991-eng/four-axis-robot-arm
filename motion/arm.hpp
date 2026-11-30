#pragma once
#include <opencv2/core.hpp>

namespace scara
{
//---------关节角与连杆区---------
// 角度都是驱动回读角，单位度。
struct JointTarget { double j2Deg = 0, j3Deg = 0; };
struct ArmModel
{
    double upperMm = 0, forearmMm = 0;
    // 有符号比例为关节转角 / 驱动转角。
    double j2Ratio = 0, j3Ratio = 0, j3StraightDeg = 0;
    int preferredSign = 1;
    double forwardRad = 0;
    JointTarget transferPose;
};

//---------标定与正逆解接口区---------
bool Arm_calibrate(ArmModel &arm, JointTarget dualLeft, JointTarget dualRight);
cv::Point2d Arm_forward(const ArmModel &arm, JointTarget joints);
bool Arm_inverse(const ArmModel &arm, cv::Point2d xy, JointTarget &joints);
}
