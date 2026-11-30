#pragma once
#include <opencv2/core.hpp>

namespace scara
{
//---------关节角与连杆区---------
struct JointTarget
{
    // J2 大臂驱动角，单位度。
    double j2Deg = 0;
    // J3 小臂驱动角，单位度。
    double j3Deg = 0;
};

struct ArmModel
{
    // 大臂连杆长度，单位毫米。
    double upperMm = 0;
    // 小臂连杆长度，单位毫米。
    double forearmMm = 0;
    // J2 大臂机械角除以驱动角，正负号表示转向。
    double j2Ratio = 0;
    // J3 肘部机械角除以驱动角，正负号表示转向。
    double j3Ratio = 0;
    // 两臂伸直时的 J3 驱动读数，单位度。
    double j3StraightDeg = 0;
    // 优先采用的肘形符号，+1 或 -1。
    int preferredSign = 1;
    // 从基座指向棋盘中心的角度，单位弧度。
    double forwardRad = 0;
    // 经过棋盘正前方的伸直换肘姿态。
    JointTarget transferPose;
};

//---------标定与正逆解接口区---------
bool Arm_calibrate(ArmModel &arm, JointTarget dualLeft, JointTarget dualRight);
cv::Point2d Arm_forward(const ArmModel &arm, JointTarget joints);
bool Arm_inverse(const ArmModel &arm, cv::Point2d xy, JointTarget &joints);
} // namespace scara
