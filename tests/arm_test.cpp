#include "app/site.hpp"
#include "tests/sim_drive.hpp"
#include <cmath>
#include <filesystem>
#include <iostream>

using namespace scara;

int main(int argc, char **argv)
{
    SiteConfig site;
    if (argc != 2 || !Site_load(argv[1], site)) return 1;
    SiteConfig absoluteSite;
    if (!Site_load(std::filesystem::absolute(argv[1]).u8string(), absoluteSite)) return 1;
    const ArmModel &arm = site.arm;
    if (std::abs(arm.j3StraightDeg + 330.127) > 1e-9 ||
        std::abs(arm.j2Ratio - 0.8057443040091145) > 1e-10) return 2;
    auto left = Arm_forward(arm, {-187.905, -744.564});
    auto right = Arm_forward(arm, {-16.454, 84.310});
    if (cv::norm(left - right) > 1e-8) return 3;

    const char *expected[] = {"LLLLLLRRR", "LLLLLLRRR", "LLLLLLRRR", "LLLLLLLRR", "LLLLLLLLR",
                              "LLLLLLLLL", "LLLLLLLLL", "LLLLLLLLL", "LLLLLLLLL", "LLLLLLLLL"};
    for (int row = 0; row < Rows; ++row)
        for (int col = 0; col < Columns; ++col)
        {
            const JointTarget pose = site.cells[row][col];
            if (cv::norm(Arm_forward(arm, pose) - site.board.cell[row][col].xy) > 1e-7) return 4;
            char side = pose.j3Deg < arm.j3StraightDeg ? 'L' : 'R';
            if (side != expected[row][col]) return 5;
        }
    JointTarget invalid;
    if (Arm_inverse(arm, {600, 0}, invalid)) return 6;

    Sim_reset();
    simPose.xy = site.cells[0][0];
    JointTarget target = site.cells[0][8];
    if (!Motion_moveXY(arm, site.heights, site.speed, target) || simMoves.size() != 3) return 7;
    if (simMoves[0].kind != 'z' || simMoves[0].pose.zDeg != site.heights.travelDeg) return 8;
    if (simMoves[1].pose.xy.j3Deg != arm.j3StraightDeg || simMoves[1].pose.xy.j2Deg != arm.transferPose.j2Deg ||
        simMoves[2].pose.xy.j2Deg != target.j2Deg || simMoves[2].pose.xy.j3Deg != target.j3Deg) return 9;
    std::cout << "90 points round-trip, upper right elbow selection and two blocking XY segments\n";
}
