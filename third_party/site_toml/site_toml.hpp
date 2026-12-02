// 预置读表器交付实测原始量，标定与逆解由课堂代码完成。
#pragma once
#include "motion/move.hpp"

namespace scara
{
struct RawCorner
{
    cv::Point2d pixel;
    JointTarget joints;
};

struct RawSite
{
    ArmModel arm;
    JointTarget dualLeft;
    JointTarget dualRight;
    RawCorner redLeft;
    RawCorner redRight;
    RawCorner blackLeft;
    cv::Point2d blackRight;
    WorkHeights heights;
    SpeedLimits speed;
    JointTarget observe;
    JointTarget discard;
    cv::Point crop;
    bool redToMove = true;
    bool humanRed = true;
    int skillLevel = 20;
    int thinkMs = 1000;
    std::string engineDir;
};

bool Config_loadToml(const std::string &path, RawSite &raw);
} // namespace scara
