// 从安装表一次性生成格点与驱动目标。
#pragma once
#include "motion/move.hpp"
#include "vision/geometry.hpp"

namespace scara
{
//---------安装标定与对局参数区---------
struct SiteConfig
{
    ArmModel arm;
    Geometry board;
    JointTarget cells[Rows][Columns]{}, observe, discard;
    WorkHeights heights;
    SpeedLimits speed;
    cv::Point crop, discardSide;
    bool redToMove = true, humanRed = true;
    int skillLevel = 20, thinkMs = 1000;
    std::string engineDir;
};

//---------安装表读取接口区---------
bool Site_load(const std::string &path, SiteConfig &site);
}
