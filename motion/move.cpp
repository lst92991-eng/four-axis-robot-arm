// 所有横移都在搬运全高执行，驱动返回时已经核对停稳。
#include "move.hpp"
#include <algorithm>
#include <cmath>

namespace scara
{
//---------横移与换肘区---------
// 由两轴当前角、目标角与速度上限同步一段横移。零行程或到位停稳返回 true，执行失败返回 false。
static bool moveSegment(JointTarget current, JointTarget target, const SpeedLimits &limits)
{
    // 取当前与目标驱动角差的绝对值，得到两轴各自行程，单位度。
    double j2TravelDeg = std::abs(target.j2Deg - current.j2Deg);
    double j3TravelDeg = std::abs(target.j3Deg - current.j3Deg);
    // 各轴行程除以各自限速，得到单独跑完所需的最短时间，单位秒。
    double j2Seconds = j2TravelDeg / limits.j2DegS;
    double j3Seconds = j3TravelDeg / limits.j3DegS;
    // 取较慢完成的轴作为共同段时间，两轴都无行程时可直接进入下一步。
    double segmentSeconds = std::max(j2Seconds, j3Seconds);
    if (segmentSeconds == 0)
        return true;

    // 以同一段时间反算各轴速度，单位度/秒，长短行程都按同一时长完成。
    double j2SpeedDegS = j2TravelDeg / segmentSeconds;
    double j3SpeedDegS = j3TravelDeg / segmentSeconds;
    // 下发两轴目标并等待驱动反馈，停稳后才允许后续升降。
    return Drive_moveXY(target, j2SpeedDegS, j3SpeedDegS);
}

// 输入机械模型、Z 工作层、速度上限和目标驱动角。抬升及横移全部到位返回 true，任一步失败返回 false。
bool Motion_moveXY(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target)
{
    // 读取两轴当前位置作为段起点，也用于确定当前属于哪侧肘形。
    DrivePose pose;
    if (!Drive_readPose(pose))
        return false;

    // 横移前先把吸头抬到搬运全高，给吸头和棋子留出净空。
    if (!Drive_moveZ(z.travelDeg, limits.zDegS))
        return false;

    // 把当前和目标 J3 读数都改成相对伸直位的驱动角偏差。
    double currentOffsetDeg = pose.xy.j3Deg - arm.j3StraightDeg;
    double targetOffsetDeg = target.j3Deg - arm.j3StraightDeg;
    // 异号表示跨过伸直位。两侧都超过 5° 驱动角时才加过渡点。
    bool oppositeSides = currentOffsetDeg * targetOffsetDeg < 0;
    bool currentBent = std::abs(currentOffsetDeg) > 5;
    bool targetBent = std::abs(targetOffsetDeg) > 5;

    if (oppositeSides && currentBent && targetBent)
    {
        // 换肘先从当前停点到棋盘正前方的伸直姿态。
        if (!moveSegment(pose.xy, arm.transferPose, limits))
            return false;

        // 后半段按过渡点实际停稳时的角度分配速度。
        if (!Drive_readPose(pose))
            return false;
    }

    // 需要换肘时从实际过渡停点出发，否则直接去目标。
    return moveSegment(pose.xy, target, limits);
}

//---------取放与吃子区---------
// 按源点驱动角和 Z 工作层吸取一枚棋子。吸合等待并抬到搬运层返回 true，任一步失败返回 false。
// Z 高 ^  ---------------- travelDeg   搬运全高
//         ---------------- releaseDeg  盘内释放高度
//         ---------------- pickupDeg   吸头贴住棋子的高度
// 两个低层的相对高度以示教为准，可以重合。
static bool Motion_pick(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget source)
{
    // 沿搬运层到起点上方停稳，让吸头对准棋子中心。
    if (!Motion_moveXY(arm, z, limits, source))
        return false;

    // 垂直下探到贴子层，缩小吸头与棋子的间隙再吸合。
    if (!Drive_moveZ(z.pickupDeg, limits.zDegS))
        return false;

    // 接近棋子后再打开电磁铁，确认输出已切换到吸合状态。
    if (!Drive_magnet(true))
        return false;

    // 吸合还需要时间，在抬升前按示教毫秒数等待。
    if (!Drive_wait(z.gripMs))
        return false;

    // 吸稳后垂直抬回搬运层，下一段横移才有净空。
    return Drive_moveZ(z.travelDeg, limits.zDegS);
}

// 把已吸住的棋子送到目标，按示教高度释放并抬回搬运层。步骤完整返回 true，动作失败返回 false。
static bool Motion_place(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target)
{
    // 抬高状态下移到落点上方，保持棋子与盘面间的净空。
    if (!Motion_moveXY(arm, z, limits, target))
        return false;

    // 在终点垂直下探到释放层，让棋子靠近落点表面。
    if (!Drive_moveZ(z.releaseDeg, limits.zDegS))
        return false;

    // 到达释放层才关磁，避免从横移高度把棋子掉在盘内。
    if (!Drive_magnet(false))
        return false;

    // 放下棋子后再垂直抬升。
    return Drive_moveZ(z.travelDeg, limits.zDegS);
}

// 用整手需要的驱动角、Z 层和吃子标志串起弃子、取放、回观察位。全程成功返回 true，任一步失败返回 false。
bool Motion_playTurn(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits,
                     JointTarget source, JointTarget target, JointTarget discard, JointTarget observe, bool capture)
{
    if (capture)
    {
        // 有吃子时，先从目标格吸走被吃棋，给本方棋子腾出落点。
        if (!Motion_pick(arm, z, limits, target))
            return false;

        // 仍在搬运全高横移，把被吃棋带到示教的盘外弃子位。
        if (!Motion_moveXY(arm, z, limits, discard))
            return false;

        // 盘外只示教了平面弃子位，直接在搬运层断磁，避免按盘内高度下探。
        if (!Drive_magnet(false))
            return false;
    }

    // 目标格腾出后，从起点取本方棋子。普通走子也从这里开始。
    if (!Motion_pick(arm, z, limits, source))
        return false;

    // 落子用盘内示教释放层，放完按原路垂直抬起。
    if (!Motion_place(arm, z, limits, target))
        return false;

    // 回观察位让出棋盘全景，由相机核对实盘结果。
    return Motion_moveXY(arm, z, limits, observe);
}
} // namespace scara
