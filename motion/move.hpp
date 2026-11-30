#pragma once
#include "arm.hpp"
namespace scara
{
struct WorkHeights { double pickupDeg = 0, releaseDeg = 0, travelDeg = 0; int gripMs = 420; };
struct SpeedLimits { double zDegS = 4800, j2DegS = 72, j3DegS = 216; };
bool Motion_moveXY(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits, JointTarget target);
bool Motion_playTurn(const ArmModel &arm, const WorkHeights &z, const SpeedLimits &limits,
                     JointTarget source, JointTarget target, JointTarget discard, JointTarget observe, bool capture);
}
