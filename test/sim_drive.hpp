#pragma once
#include "motion/move.hpp"
#include <vector>

namespace scara
{
struct SimMove { char kind; DrivePose pose; double a, b; };
extern DrivePose simPose;
extern std::vector<SimMove> simMoves;
extern bool simFailWithPiece, simStopped, simHolding;
void Sim_reset();
}
