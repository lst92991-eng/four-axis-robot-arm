// 由实测电机角算出三点毫米，再预算整张格点目标。
#include "site.hpp"
#include "vision/capture.hpp"
#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
namespace scara
{
using Node = toml::node_view<const toml::node>;
static double number(Node value) { return value.value<double>().value_or(std::numeric_limits<double>::quiet_NaN()); }
static bool pair(Node value, JointTarget &out)
{
    out = {number(value[0]), number(value[1])};
    return std::isfinite(out.j2Deg) && std::isfinite(out.j3Deg);
}
static BoardPoint corner(Node value, const ArmModel &arm)
{
    return {{number(value[0]), number(value[1])}, Arm_forward(arm, {number(value[2]), number(value[3])})};
}
//---------读取安装表和生成格点区---------
bool Site_load(const std::string &path, SiteConfig &site)
{
    std::ifstream input(std::filesystem::u8path(path));
    auto parsed = toml::parse(input, path);
    if (!parsed) return false;
    const auto &table = parsed.table();
    auto arm = table["arm"], z = table["z"], motion = table["motion"], game = table["game"];
    JointTarget left, right;
    site.arm.upperMm = number(arm["upper_mm"]);
    site.arm.forearmMm = number(arm["forearm_mm"]);
    site.arm.j2Ratio = arm["j2_ratio"].value_or(0.0);
    site.arm.j3Ratio = number(arm["j3_ratio"]);
    if (!pair(arm["dual_left_deg"], left) || !pair(arm["dual_right_deg"], right) ||
        !Arm_calibrate(site.arm, left, right)) return false;

    double touch = number(z["touch_deg"]);
    auto &h = site.heights;
    h = {touch, z["release_deg"].value_or(touch), number(z["travel_deg"]), z["grip_ms"].value_or(420)};
    auto speed = motion["speed_deg_s"];
    site.speed = {number(speed[0]), number(speed[1]), number(speed[2])};
    if (!(h.travelDeg > h.pickupDeg && h.travelDeg > h.releaseDeg) ||
        !std::isfinite(h.travelDeg - std::min(h.pickupDeg, h.releaseDeg)) || h.gripMs < 0) return false;
    if (!(site.speed.zDegS > 0 && site.speed.zDegS <= 4800 &&
          site.speed.j2DegS > 0 && site.speed.j2DegS <= 1440 &&
          site.speed.j3DegS > 0 && site.speed.j3DegS <= 1440)) return false;
    if (!pair(motion["observe_deg"], site.observe) || !pair(motion["discard_deg"], site.discard)) return false;

    auto crop = table["camera"]["crop_px"];
    site.crop = {crop[0].value_or(-1), crop[1].value_or(-1)};
    if (site.crop.x < 0 || site.crop.y < 0 || site.crop.x > ImageWidth - YoloSize ||
        site.crop.y > ImageHeight - YoloSize) return false;
    site.humanRed = game["human_red"].value_or(true);
    site.redToMove = game["red_to_move"].value_or(true);
    site.skillLevel = std::clamp(game["skill_level"].value_or(20), 0, 20);
    site.thinkMs = std::clamp(game["think_ms"].value_or(1000), 1, 10000);
    site.engineDir = game["engine_dir"].value_or("engine/pikafish-2023-03-05");

    auto board = table["board"];
    BoardPoint redLeft = corner(board["red_left"], site.arm);
    BoardPoint redRight = corner(board["red_right"], site.arm);
    BoardPoint blackLeft = corner(board["black_left"], site.arm);
    // 缺失坐标或重叠的标定点无法建立棋盘。
    double pixelArea = (redRight.pixel - redLeft.pixel).cross(blackLeft.pixel - redLeft.pixel);
    if (!std::isfinite(pixelArea) || pixelArea == 0) return false;
    site.board = Geometry_calibrate(redLeft, redRight, blackLeft);
    cv::Point2d center = (blackLeft.xy + redRight.xy) / 2;
    site.arm.forwardRad = std::atan2(center.y, center.x);
    site.arm.transferPose = {site.arm.forwardRad * (180.0 / CV_PI) / site.arm.j2Ratio, site.arm.j3StraightDeg};
    cv::Point2d discardOffset = Arm_forward(site.arm, site.discard) - blackLeft.xy;
    site.discardSide = Geometry_boardSide(Geometry_gridPoint(discardOffset, site.board.rowStep.xy, site.board.columnStep.xy));
    if (site.discardSide == cv::Point{}) return false;
    for (int row = 0; row < Rows; ++row)
        for (int col = 0; col < Columns; ++col)
            if (!Arm_inverse(site.arm, site.board.cell[row][col].xy, site.cells[row][col])) return false;
    return true;
}
}
