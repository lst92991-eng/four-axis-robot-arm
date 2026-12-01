// 约定双肘标定、连杆运动学与驱动角的换算接口。
#pragma once
#include <opencv2/core.hpp>

namespace scara
{
//---------关节角与连杆区---------
// 保存一对横移轴驱动角，安装示教、反馈与动作目标共用。
struct JointTarget
{
    // J2 大臂驱动角，单位度。
    double j2Deg = 0;
    // J3 小臂驱动角，单位度。
    double j3Deg = 0;
};

// 保存两连杆尺寸、关节映射和选肘依据，供标定、正逆解与横移使用。
struct ArmModel
{
    // 大臂连杆长度，单位毫米。
    double upperMm = 0;
    // 小臂连杆长度，单位毫米。
    double forearmMm = 0;
    // J2 大臂机械角与驱动角的比值，无量纲。符号表示转向。
    double j2Ratio = 0;
    // J3 肘部机械角与驱动角的比值，无量纲。符号表示转向。
    double j3Ratio = 0;
    // 两臂伸直时的 J3 驱动读数，单位度。
    double j3StraightDeg = 0;
    // 优先采用的肘形符号，+1 或 -1。
    int preferredSign = 1;
    // 从基座指向棋盘中心的角度，单位弧度。
    double forwardRad = 0;
    // 经过棋盘正前方的伸直换肘姿态，以 J2、J3 驱动角度保存。
    JointTarget transferPose;
};

//---------标定与正逆解接口区---------
// 用同一交点的左右肘驱动角更新 arm 的伸直参考、J2 比值和优先肘形。标定成立返回 true，读数或比例无效返回 false。
bool Arm_calibrate(ArmModel &arm, JointTarget dualLeft, JointTarget dualRight);
// 输入已标定的 arm 和两轴驱动角度，返回吸头在基座平面上的 X、Y 毫米坐标。
cv::Point2d Arm_forward(const ArmModel &arm, JointTarget joints);
// 输入基座 X、Y 毫米坐标和棋盘方向。能在正前方半平面选解时写入 joints 并返回 true，方向无效或目标不可达时返回 false。
bool Arm_inverse(const ArmModel &arm, cv::Point2d xy, JointTarget &joints);
} // namespace scara
