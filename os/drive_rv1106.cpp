// RV1106 扩展板接口。SPI-CAN 和磁铁接入完成后，在这里实现成段驱动。
#include "drive.hpp"

namespace scara
{
// 目前没有可用的板端传输，开局时直接报告驱动未就绪。
bool Drive_open() { return false; }
bool Drive_readPose(DrivePose &) { return false; }
bool Drive_moveZ(double, double) { return false; }
bool Drive_moveXY(JointTarget, double, double) { return false; }
bool Drive_wait(int) { return false; }
// 此实现从未开启功率，退出只接受关断。
bool Drive_magnet(bool on) { return !on; }
bool Drive_stop() { return true; }
}
