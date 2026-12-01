#include "app/site.hpp"
#include "test/sim_drive.hpp"
#include <cmath>
#include <filesystem>
#include <iostream>

using namespace scara;

int main(int argc, char **argv)
{
    SiteConfig site;
    if (argc != 2 || !site.load(argv[1])) return 1;
    SiteConfig absoluteSite;
    if (!absoluteSite.load(std::filesystem::absolute(argv[1]).u8string())) return 1;
    const ArmModel &arm = site.arm;
    if (std::abs(arm.j3StraightDeg() + 330.127) > 1e-9 ||
        std::abs(arm.j2Ratio() - 0.8057443040091145) > 1e-10) return 2;
    auto left = arm.forward({-187.905, -744.564});
    auto right = arm.forward({-16.454, 84.310});
    if (cv::norm(left - right) > 1e-8) return 3;

    const char *expected[] = {"LLLLLLRRR", "LLLLLLRRR", "LLLLLLRRR", "LLLLLLLRR", "LLLLLLLLR",
                              "LLLLLLLLL", "LLLLLLLLL", "LLLLLLLLL", "LLLLLLLLL", "LLLLLLLLL"};
    for (int row = 0; row < Rows; ++row)
        for (int col = 0; col < Columns; ++col)
        {
            const JointTarget pose = site.cells[row][col];
            if (cv::norm(arm.forward(pose) - site.board.at(row, col).xy) > 1e-7) return 4;
            char side = pose.j3Deg < arm.j3StraightDeg() ? 'L' : 'R';
            if (side != expected[row][col]) return 5;
        }
    // 仿真弃子对应行 5、列 9.25，距最外列超过一格。
    cv::Point2d edge = site.board.at(5, 8).xy;
    cv::Point2d step = edge - site.board.at(5, 7).xy;
    cv::Point2d discard = arm.forward(site.discard);
    if (cv::norm(discard - edge - 1.25 * step) > 1e-7) return 10;

    JointTarget invalid;
    if (arm.inverse({600, 0}, invalid)) return 6;

    Sim_reset();
    simPose.xy = site.cells[0][0];
    JointTarget target = site.cells[0][8];
    Drive drive;
    ArmMotion motion(drive, arm, site.heights, site.speed);
    if (!motion.moveXY(target) || simMoves.size() != 3) return 7;
    if (simMoves[0].kind != 'z' || simMoves[0].pose.zDeg != site.heights.travelDeg) return 8;
    JointTarget transfer = arm.transferPose();
    if (simMoves[1].pose.xy.j3Deg != arm.j3StraightDeg() || simMoves[1].pose.xy.j2Deg != transfer.j2Deg ||
        simMoves[2].pose.xy.j2Deg != target.j2Deg || simMoves[2].pose.xy.j3Deg != target.j3Deg) return 9;

    // 不等长时仍用通用公式。让左右肘都指向基座正 X 轴，再核对比例。
    ArmModel unequal;
    unequal.configure(275, 240, -1.0 / 3.0);
    double bias = std::atan2(240 * std::sin(CV_PI / 3), 275 + 240 * std::cos(CV_PI / 3));
    double driveBiasDeg = bias * 180.0 / CV_PI / 0.8;
    JointTarget leftUnequal{-driveBiasDeg, -600};
    JointTarget rightUnequal{driveBiasDeg, -240};
    if (!unequal.calibrate(leftUnequal, rightUnequal) || std::abs(unequal.j2Ratio() - 0.8) > 1e-10) return 11;
    if (cv::norm(unequal.forward(leftUnequal) - unequal.forward(rightUnequal)) > 1e-8) return 12;

    // 棋盘前方角略小于 +π，目标方向略大于 -π，逆解需要折回一圈。
    unequal.setForwardDirection(CV_PI - 0.02);
    cv::Point2d acrossPi(-300, -10);
    JointTarget wrapped;
    if (!unequal.inverse(acrossPi, wrapped) ||
        cv::norm(unequal.forward(wrapped) - acrossPi) > 1e-7) return 13;

    std::cout << "90 points round-trip, upper right elbow selection and two blocking XY segments\n";
}
