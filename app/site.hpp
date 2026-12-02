// 封装现场安装标定配置类，一次加载生成整局共用的格点与驱动目标。
#pragma once
#include "motion/move.hpp"
#include "vision/geometry.hpp"

namespace scara
{
//---------安装标定与对局参数类---------
class SiteConfig
{
public:
    // 从 path 读取实测 TOML 并完成双肘标定、弃子净空核对与 90 格逆解，成功返回 true。
    bool load(const std::string &path);

    // 连杆尺寸、带方向的关节换算和换肘姿态。
    ArmModel arm;
    // 四点透视映射生成的 90 格原图像素坐标表。
    BoardGeometry board;
    // 实物示教三点单独推算的各交点基座毫米坐标，与视觉共用行列号。
    cv::Point2d cellsMm[Rows][Columns]{};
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
} // namespace scara
