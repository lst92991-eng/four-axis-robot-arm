// 所有横移都在搬运全高执行，驱动返回时已经核对停稳。
#include "move.hpp"
#include <algorithm>
#include <cmath>

namespace scara
{
//---------横移与换肘区---------
static bool moveSegment(JointTarget current, JointTarget target, const SpeedLimits &limits)
{
    // 两轴各自按限速计算行程所需时间，单位秒。
    double j2TravelDeg = std::abs(target.j2Deg - current.j2Deg);
    double j3TravelDeg = std::abs(target.j3Deg - current.j3Deg);
    double j2Seconds = j2TravelDeg / limits.j2DegS;
    double j3Seconds = j3TravelDeg / limits.j3DegS;
    double segmentSeconds = std::max(j2Seconds, j3Seconds);
    if (segmentSeconds == 0)
        return true;

    // 取较长的时间为本段共同时间，分配两轴速度。
    double j2SpeedDegS = j2TravelDeg / segmentSeconds;
    double j3SpeedDegS = j3TravelDeg / segmentSeconds;
    return Drive_moveXY(target, j2SpeedDegS, j3SpeedDegS);
}

bool Motion_moveXY(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target)
{
    // 从反馈取得当前姿态。横移前先抬到搬运全高。
    DrivePose pose;
    if (!Drive_readPose(pose))
        return false;

    if (!Drive_moveZ(z.travelDeg, limits.zDegS))
        return false;

    // 起点终点分居伸直位两侧、且都超出 5° 驱动角时，先经过伸直姿态。
    double currentOffsetDeg = pose.xy.j3Deg - arm.j3StraightDeg;
    double targetOffsetDeg = target.j3Deg - arm.j3StraightDeg;
    bool oppositeSides = currentOffsetDeg * targetOffsetDeg < 0;
    bool currentBent = std::abs(currentOffsetDeg) > 5;
    bool targetBent = std::abs(targetOffsetDeg) > 5;

    if (oppositeSides && currentBent && targetBent)
    {
        if (!moveSegment(pose.xy, arm.transferPose, limits))
            return false;

        // 后半段按过渡点实际停稳时的角度分配速度。
        if (!Drive_readPose(pose))
            return false;
    }

    return moveSegment(pose.xy, target, limits);
}

//---------取放与吃子区---------
static bool Motion_pick(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget source)
{
    // 在棋子上方停稳，再下探到贴子高度。
    if (!Motion_moveXY(arm, z, limits, source))
        return false;

    if (!Drive_moveZ(z.pickupDeg, limits.zDegS))
        return false;

    // 留出吸合时间，随后垂直抬到搬运高度。
    if (!Drive_magnet(true))
        return false;

    if (!Drive_wait(z.gripMs))
        return false;

    return Drive_moveZ(z.travelDeg, limits.zDegS);
}

static bool Motion_place(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target)
{
    // 横移到终点后下探，等到释放高度再断电放子。
    if (!Motion_moveXY(arm, z, limits, target))
        return false;

    if (!Drive_moveZ(z.releaseDeg, limits.zDegS))
        return false;

    if (!Drive_magnet(false))
        return false;

    // 放下棋子后再垂直抬升。
    return Drive_moveZ(z.travelDeg, limits.zDegS);
}

bool Motion_playTurn(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits,
                     JointTarget source, JointTarget target, JointTarget discard, JointTarget observe, bool capture)
{
    if (capture)
    {
        // 先把被吃棋子送出棋盘，在弃子位从搬运高度释放。
        if (!Motion_pick(arm, z, limits, target))
            return false;

        if (!Motion_moveXY(arm, z, limits, discard))
            return false;

        if (!Drive_magnet(false))
            return false;
    }

    // 搬自己的棋子到终点，回观察位让相机核对。
    if (!Motion_pick(arm, z, limits, source))
        return false;

    if (!Motion_place(arm, z, limits, target))
        return false;

    return Motion_moveXY(arm, z, limits, observe);
}
} // namespace scara
