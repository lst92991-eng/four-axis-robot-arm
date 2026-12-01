// 约定取放工作高度、驱动反馈和一手棋的运动接口。
#pragma once
#include "arm.hpp"

namespace scara
{
//---------取放参数区---------
// 保存示教的三个 Z 工作层和吸合时间，供取子与放子使用。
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

// 保存各轴的驱动速度上限，横移调度据此求两轴共同段时间。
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
// 保存驱动反馈的三轴姿态，用于抬升、同步横移和换肘计算。
struct DrivePose
{
    // 当前 J1 驱动角，单位度。
    double zDeg = 0;
    // 当前 J2、J3 驱动角，单位度。
    JointTarget xy;
};

// 接入驱动并检查节点与机械参考。驱动就绪返回 true，连接或参考检查失败返回 false。
bool Drive_open();
// 读取三轴驱动角度。取得有效反馈时写入 pose 并返回 true，无法确认时返回 false。
bool Drive_readPose(DrivePose &pose);
// 以目标驱动角度和限速下发 J1 成段升降，速度单位度/秒。反馈到位且停稳返回 true，动作失败返回 false。
bool Drive_moveZ(double target, double speed);
// 下发 J2、J3 的目标驱动角与各轴速度（度/秒）。两轴到位且停稳返回 true，命令或反馈失败返回 false。
bool Drive_moveXY(JointTarget target, double j2Speed, double j3Speed);
// 按 on 请求吸合或关断电磁铁。后端确认输出返回 true，未确认返回 false。
bool Drive_magnet(bool on);
// 保持设备通信并等待指定毫秒数，让磁铁吸稳。等待完整结束返回 true，设备异常中断返回 false。
bool Drive_wait(int milliseconds);
// 请求停止驱动。反馈确认停稳返回 true，停车或回读失败返回 false。
bool Drive_stop();

//---------搬棋接口区---------
// 按 arm、z 和速度上限先抬到搬运层，再横移至 target。各段均到位并停稳返回 true，任一步失败返回 false。
bool Motion_moveXY(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target);
// 输入各位置的驱动角及吃子标志，按弃子、取放和回观察位的次序执行。全部动作完成返回 true，任一步失败返回 false。
bool Motion_playTurn(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits,
                     JointTarget source, JointTarget target, JointTarget discard, JointTarget observe, bool capture);
} // namespace scara
