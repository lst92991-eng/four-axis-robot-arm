// 按实际取放次序调用驱动。所有横移在搬运全高执行。
#include "move.hpp"
#include <algorithm>
#include <cmath>

namespace scara
{
//---------横移与换肘区---------
static bool moveSegment(JointTarget current, JointTarget target, const SpeedLimits &limits)
{
    double dj2 = std::abs(target.j2Deg - current.j2Deg);
    double dj3 = std::abs(target.j3Deg - current.j3Deg);
    double seconds = std::max(dj2 / limits.j2DegS, dj3 / limits.j3DegS);
    if (seconds == 0) return true;

    // 按同一段时间分配两轴速度。驱动等到位后返回。
    return Drive_moveXY(target, dj2 / seconds, dj3 / seconds);
}

bool Motion_moveXY(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target)
{
    DrivePose pose;
    if (!Drive_readPose(pose)) return false;
    if (!Drive_moveZ(z.travelDeg, limits.zDegS)) return false;

    // 两端离伸直位超过 5° 且分属两侧时，先走伸直过渡点。
    double currentSide = pose.xy.j3Deg - arm.j3StraightDeg;
    double targetSide = target.j3Deg - arm.j3StraightDeg;
    if (currentSide * targetSide < 0 && std::abs(currentSide) > 5 && std::abs(targetSide) > 5)
    {
        if (!moveSegment(pose.xy, arm.transferPose, limits)) return false;
        if (!Drive_readPose(pose)) return false;
    }
    return moveSegment(pose.xy, target, limits);
}

//---------取放与吃子区---------
static bool Motion_pick(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget source)
{
    if (!Motion_moveXY(arm, z, limits, source)) return false;
    if (!Drive_moveZ(z.pickupDeg, limits.zDegS)) return false;
    if (!Drive_magnet(true)) return false;
    if (!Drive_wait(z.gripMs)) return false;

    // 磁铁吸住棋子后抬回搬运高度。
    return Drive_moveZ(z.travelDeg, limits.zDegS);
}

static bool Motion_place(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target)
{
    if (!Motion_moveXY(arm, z, limits, target)) return false;
    if (!Drive_moveZ(z.releaseDeg, limits.zDegS)) return false;
    if (!Drive_magnet(false)) return false;

    // 已放下棋子，吸头升回搬运高度。
    return Drive_moveZ(z.travelDeg, limits.zDegS);
}

bool Motion_playTurn(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits,
                     JointTarget source, JointTarget target, JointTarget discard, JointTarget observe, bool capture)
{
    if (capture)
    {
        // 被吃棋在盘外从搬运高度释放。
        if (!Motion_pick(arm, z, limits, target)) return false;
        if (!Motion_moveXY(arm, z, limits, discard)) return false;
        if (!Drive_magnet(false)) return false;
    }
    if (!Motion_pick(arm, z, limits, source)) return false;
    if (!Motion_place(arm, z, limits, target)) return false;
    return Motion_moveXY(arm, z, limits, observe);
}
} // namespace scara
