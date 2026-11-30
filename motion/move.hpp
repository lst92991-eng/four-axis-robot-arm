#pragma once
#include "arm.hpp"

namespace scara
{
//---------取放参数区---------
struct WorkHeights
{
    // 吸头贴住棋子时的 J1 驱动角，单位度。
    double pickupDeg = 0;
    // 断电放子时的 J1 驱动角，单位度。
    double releaseDeg = 0;
    // 横移时的全高 J1 驱动角，单位度。
    double travelDeg = 0;
    // 电磁铁吸合后等待的毫秒数。
    int gripMs = 420;
};

struct SpeedLimits
{
    // J1 升降的最高驱动速度，单位度/秒。
    double zDegS = 4800;
    // J2 大臂的最高驱动速度，单位度/秒。
    double j2DegS = 72;
    // J3 小臂的最高驱动速度，单位度/秒。
    double j3DegS = 216;
};

//---------驱动硬件接口区---------
struct DrivePose
{
    // 当前 J1 驱动角，单位度。
    double zDeg = 0;
    // 当前 J2、J3 驱动角，单位度。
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
