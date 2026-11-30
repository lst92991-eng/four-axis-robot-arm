// RV1106 扩展板到位后，在这里接入 SPI-CAN 与电磁铁控制。
#include "move.hpp"

namespace scara
{
//---------设备连接与反馈区---------
// 接通总线后，核对驱动节点与机械参考。
bool Drive_open()
{
    return false;
}

// 读取 J1、J2、J3 的实际驱动角。
bool Drive_readPose(DrivePose &)
{
    return false;
}

//---------电机运动区---------
// 向 J1 下发目标和速度，等停稳回读。
bool Drive_moveZ(double, double)
{
    return false;
}

// 向 J2、J3 下发本段目标，等两轴到位。
bool Drive_moveXY(JointTarget, double, double)
{
    return false;
}

//---------吸放与停车区---------
// 控制扩展板 H 桥，按回读报告吸合或关断。
bool Drive_magnet(bool)
{
    return false;
}

// 吸合等待以毫秒计，等待期间维持驱动通信。
bool Drive_wait(int)
{
    return false;
}

// 核对各轴停稳。
bool Drive_stop()
{
    return false;
}
} // namespace scara
