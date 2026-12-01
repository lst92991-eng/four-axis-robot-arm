// 封装两连杆机械臂的双肘标定、正逆运动学与换肘过渡姿态。
#pragma once
#include <opencv2/core.hpp>

namespace scara
{
//---------关节目标区---------
// 保存一对横移轴驱动角，安装示教、反馈与动作目标共用。
struct JointTarget
{
    // J2 大臂驱动角，单位度。
    double j2Deg = 0;
    // J3 小臂驱动角，单位度。
    double j3Deg = 0;
};

//---------连杆运动学类---------
class ArmModel
{
public:
    // 设置大臂/小臂长度（毫米）及关节传动比，j2Ratio 为 0 时由双肘标定反算。
    void configure(double upperMm, double forearmMm, double j3Ratio, double j2Ratio = 0);
    // 用同一交点的左右肘驱动角标定伸直参考、J2 比值和优先肘形，成立返回 true。
    bool calibrate(JointTarget dualLeft, JointTarget dualRight);
    // 以弧度设置从基座指向棋盘正前方的方向，并同步计算伸直换肘姿态。
    void setForwardDirection(double forwardRad);
    // 根据棋盘中心在基座平面上的毫米坐标设置正前方与换肘姿态。
    void setBoardCenter(cv::Point2d centerMm);

    // 输入 J2、J3 驱动角度，正解得到吸头在基座平面上的 X、Y 毫米坐标。
    cv::Point2d forward(JointTarget joints) const;
    // 输入基座 X、Y 毫米坐标，在正前方半平面选出可达的 J2、J3 驱动角度。
    bool inverse(cv::Point2d xy, JointTarget &joints) const;

    double j2Ratio() const { return j2Ratio_; }
    double j3StraightDeg() const { return j3StraightDeg_; }
    JointTarget transferPose() const { return transferPose_; }

private:
    // 大臂连杆长度，单位毫米。
    double upperMm_ = 0;
    // 小臂连杆长度，单位毫米。
    double forearmMm_ = 0;
    // J2 大臂机械角与驱动角的比值，符号表示转向。
    double j2Ratio_ = 0;
    // J3 肘部机械角与驱动角的比值，符号表示转向。
    double j3Ratio_ = 0;
    // 两臂伸直时的 J3 驱动读数，单位度。
    double j3StraightDeg_ = 0;
    // 优先采用的肘形符号，+1 或 -1。
    int preferredSign_ = 1;
    // 从基座指向棋盘中心的角度，单位弧度。
    double forwardRad_ = 0;
    // 经过棋盘正前方的伸直换肘姿态，以 J2、J3 驱动角度保存。
    JointTarget transferPose_;
};
} // namespace scara
