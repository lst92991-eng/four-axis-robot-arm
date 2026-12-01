// 一次安装标定生成对局使用的格点与驱动目标。
#pragma once
#include "motion/move.hpp"
#include "vision/geometry.hpp"

namespace scara
{
//---------安装标定与对局参数区---------
// 保存开局前准备好的数据，供视觉核盘和机械臂取放共用。
struct SiteConfig
{
    // 连杆尺寸、带方向的关节换算和换肘姿态。
    ArmModel arm;
    // 固定棋盘的像素坐标与基座毫米坐标。
    Geometry board;
    // 各交点的 J2、J3 目标驱动角，单位度。
    JointTarget cells[Rows][Columns]{};
    // 相机核盘时机械臂停留的驱动角，单位度。
    JointTarget observe;
    // 盘外释放被吃棋子的驱动角，单位度。
    JointTarget discard;
    // Z 轴的贴子、释放和搬运高度，以 J1 驱动角度表示。
    WorkHeights heights;
    // 每个运动轴的最大驱动速度，单位度/秒。
    SpeedLimits speed;
    // YOLO 裁剪左上角，单位原图像素。
    cv::Point crop;
    // 开局时是否先走红方。
    bool redToMove = true;
    // 操作者是否执红方。
    bool humanRed = true;
    // Pikafish 棋力等级。
    int skillLevel = 20;
    // 电脑每手思考的时间，单位毫秒。
    int thinkMs = 1000;
    // Pikafish 程序和权重所在目录。
    std::string engineDir;
};

//---------安装表读取接口区---------
// 从 path 读实测表并校准关节与棋盘。标定、弃子净空和 90 格逆解通过后写入 site 并返回 true，失败返回 false。
bool Site_load(const std::string &path, SiteConfig &site);
} // namespace scara
