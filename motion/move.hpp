// 封装底层驱动设备类与成段取放搬棋控制器类。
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

// 保存驱动反馈的三轴姿态，用于抬升、同步横移和换肘计算。
struct DrivePose
{
    // 当前 J1 驱动角，单位度。
    double zDeg = 0;
    // 当前 J2、J3 驱动角，单位度。
    JointTarget xy;
};

//---------驱动硬件类---------
class Drive
{
public:
    // 接入驱动并检查节点与机械参考，就绪返回 true。
    bool open();
    // 读取三轴驱动角度，取得有效反馈时写入 pose 并返回 true。
    bool readPose(DrivePose &pose);
    // 以目标驱动角度和限速（度/秒）下发 J1 成段升降，到位且停稳返回 true。
    bool moveZ(double targetDeg, double speedDegS);
    // 下发 J2、J3 目标驱动角与各轴速度（度/秒），两轴到位且停稳返回 true。
    bool moveXY(JointTarget target, double j2SpeedDegS, double j3SpeedDegS);
    // 按 on 请求吸合或关断电磁铁，后端确认输出返回 true。
    bool setMagnet(bool on);
    // 保持设备通信并等待指定毫秒数让磁铁吸稳，完整结束返回 true。
    bool wait(int milliseconds);
    // 请求停止驱动，反馈确认各轴停稳返回 true。
    bool stop();
};

//---------成段搬棋动作类---------
class ArmMotion
{
public:
    ArmMotion(Drive &drive, const ArmModel &arm, const WorkHeights &heights, const SpeedLimits &limits);

    // 先抬到搬运全高，再横移（必要时经伸直过渡姿态换肘）至 target。
    bool moveXY(JointTarget target);
    // 沿搬运层前往起点下探吸取一枚棋子，吸稳后抬回搬运层。
    bool pick(JointTarget source);
    // 沿搬运层把已吸棋子送到落点释放，关磁后抬回搬运层。
    bool place(JointTarget target);
    // 按弃子（若吃子）、取放本方棋子、回观察位的顺序完成整手动作。
    bool playTurn(JointTarget source, JointTarget target,
                  JointTarget discard, JointTarget observe, bool capture);

private:
    bool moveSegment(JointTarget current, JointTarget target);

    Drive &drive_;
    ArmModel arm_;
    WorkHeights heights_;
    SpeedLimits limits_;
};
} // namespace scara
