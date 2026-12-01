// 保留 RV1106 扩展板驱动接入点，当前占位实现统一报告设备未就绪。
#include "move.hpp"

namespace scara
{
//---------设备连接与反馈区---------
// 接入 SPI-CAN 后应核对驱动节点与机械参考。当前返回 false，禁止以未确认姿态开始动作。
bool Drive::open()
{
    return false;
}

// 接入后由反馈写入 J1、J2、J3 实际驱动角度。当前返回 false，调用方得不到有效姿态。
bool Drive::readPose(DrivePose &)
{
    return false;
}

//---------电机运动区---------
// J1 使用目标驱动角度和度/秒限速，到位停稳才可继续。当前返回 false。
bool Drive::moveZ(double, double)
{
    return false;
}

// J2、J3 使用同一段的目标驱动角和各轴速度。当前返回 false，横移到位尚无实机反馈。
bool Drive::moveXY(JointTarget, double, double)
{
    return false;
}

//---------吸放与停车区---------
// 扩展板 H 桥负责吸合或关断，待接入后由输出反馈判定。当前返回 false。
bool Drive::setMagnet(bool)
{
    return false;
}

// 等待指定毫秒数以吸稳棋子，同时维持驱动通信。当前返回 false。
bool Drive::wait(int)
{
    return false;
}

// 停机请求须等驱动反馈确认各轴停稳。当前返回 false，表示停车未获确认。
bool Drive::stop()
{
    return false;
}
} // namespace scara
