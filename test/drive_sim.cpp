// 离线动作只更新仿真姿态，并记录成段命令与收尾。
#include "test/sim_drive.hpp"

namespace scara
{
DrivePose simPose;
std::vector<SimMove> simMoves;
bool simFailWithPiece = false, simStopped = false, simHolding = false;

void Sim_reset()
{
    simPose = {};
    simMoves.clear();
    simFailWithPiece = simStopped = simHolding = false;
}
bool Drive::open() { return true; }
bool Drive::readPose(DrivePose &pose) { pose = simPose; return true; }
bool Drive::moveZ(double target, double speed)
{
    if (simFailWithPiece && simHolding) return false;
    simPose.zDeg = target;
    simMoves.push_back({'z', simPose, speed, 0});
    return true;
}
bool Drive::moveXY(JointTarget target, double j2Speed, double j3Speed)
{
    simPose.xy = target;
    simMoves.push_back({'x', simPose, j2Speed, j3Speed});
    return true;
}
bool Drive::setMagnet(bool on)
{
    simHolding = on;
    simMoves.push_back({on ? '+' : '-', simPose, 0, 0});
    return true;
}
bool Drive::wait(int ms) { simMoves.push_back({'w', simPose, double(ms), 0}); return true; }
bool Drive::stop() { simStopped = true; return true; }
}
