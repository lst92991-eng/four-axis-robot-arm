#pragma once
#include "motion/arm.hpp"

namespace scara
{
struct DrivePose
{
    double zDeg = 0;
    JointTarget xy;
};
bool Drive_open();
bool Drive_readPose(DrivePose &pose);
// 发送成段目标，核对本次到位与停稳回读。速度单位度/秒。
bool Drive_moveZ(double target, double speed);
bool Drive_moveXY(JointTarget target, double j2Speed, double j3Speed);
bool Drive_magnet(bool on);
bool Drive_wait(int milliseconds);
bool Drive_stop();
}
