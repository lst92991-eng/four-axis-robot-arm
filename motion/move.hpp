#pragma once
#include "arm.hpp"

namespace scara
{
//---------取放参数区---------
struct WorkHeights
{
    // Z 轴驱动角，单位度。吸合等待时间用毫秒。
    double pickupDeg = 0, releaseDeg = 0, travelDeg = 0;
    int gripMs = 420;
};

struct SpeedLimits
{
    double zDegS = 4800, j2DegS = 72, j3DegS = 216;
};

//---------驱动硬件接口区---------
struct DrivePose
{
    double zDeg = 0;
    JointTarget xy;
};

bool Drive_open();
bool Drive_readPose(DrivePose &pose);
// 下发成段目标，等反馈到位与停稳。速度单位度/秒。
bool Drive_moveZ(double target, double speed);
bool Drive_moveXY(JointTarget target, double j2Speed, double j3Speed);
bool Drive_magnet(bool on);
bool Drive_wait(int milliseconds);
bool Drive_stop();

//---------搬棋接口区---------
bool Motion_moveXY(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target);
bool Motion_playTurn(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits,
                     JointTarget source, JointTarget target, JointTarget discard, JointTarget observe, bool capture);
} // namespace scara
