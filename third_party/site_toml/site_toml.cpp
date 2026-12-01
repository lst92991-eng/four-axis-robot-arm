#include "site_toml.hpp"
#include "vision/capture.hpp"
#include "vision/yolo.hpp"
#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace scara
{
using Node = toml::node_view<const toml::node>;

static bool readNumber(Node node, double &value)
{
    auto number = node.value<double>();
    if (!number || !std::isfinite(*number))
        return false;
    value = *number;
    return true;
}

static bool readJoints(Node node, JointTarget &joints)
{
    return readNumber(node[0], joints.j2Deg) && readNumber(node[1], joints.j3Deg);
}

static bool readCorner(Node node, RawCorner &corner)
{
    if (!readNumber(node[0], corner.pixel.x) || !readNumber(node[1], corner.pixel.y) ||
        !readNumber(node[2], corner.joints.j2Deg) || !readNumber(node[3], corner.joints.j3Deg))
        return false;

    return corner.pixel.x >= 0 && corner.pixel.x < Camera::Width &&
           corner.pixel.y >= 0 && corner.pixel.y < Camera::Height;
}

bool Config_loadToml(const std::string &path, RawSite &raw)
{
    std::ifstream input(std::filesystem::u8path(path));
    if (!input)
        return false;
    auto parsed = toml::parse(input, path);
    if (!parsed)
        return false;
    const auto &table = parsed.table();

    RawSite measured;
    auto arm = table["arm"];
    double upperMm = 0;
    double forearmMm = 0;
    double j3Ratio = 0;
    double j2Ratio = 0;
    if (!readNumber(arm["upper_mm"], upperMm) ||
        !readNumber(arm["forearm_mm"], forearmMm) ||
        !readNumber(arm["j3_ratio"], j3Ratio))
        return false;
    if (upperMm <= 0 || forearmMm <= 0 || j3Ratio == 0)
        return false;
    if (arm["j2_ratio"] && !readNumber(arm["j2_ratio"], j2Ratio))
        return false;
    measured.arm.configure(upperMm, forearmMm, j3Ratio, j2Ratio);
    if (!readJoints(arm["dual_left_deg"], measured.dualLeft) ||
        !readJoints(arm["dual_right_deg"], measured.dualRight))
        return false;

    auto z = table["z"];
    auto &heights = measured.heights;
    if (!readNumber(z["touch_deg"], heights.pickupDeg) || !readNumber(z["travel_deg"], heights.travelDeg))
        return false;
    heights.releaseDeg = heights.pickupDeg;
    if (z["release_deg"] && !readNumber(z["release_deg"], heights.releaseDeg))
        return false;
    heights.gripMs = z["grip_ms"].value_or(420);
    if (heights.travelDeg <= heights.pickupDeg || heights.travelDeg <= heights.releaseDeg || heights.gripMs < 0)
        return false;

    auto motion = table["motion"];
    auto speed = motion["speed_deg_s"];
    auto &limits = measured.speed;
    if (!readNumber(speed[0], limits.zDegS) || !readNumber(speed[1], limits.j2DegS) ||
        !readNumber(speed[2], limits.j3DegS))
        return false;
    if (limits.zDegS <= 0 || limits.zDegS > 4800 || limits.j2DegS <= 0 || limits.j2DegS > 1440 ||
        limits.j3DegS <= 0 || limits.j3DegS > 1440)
        return false;
    if (!readJoints(motion["observe_deg"], measured.observe) ||
        !readJoints(motion["discard_deg"], measured.discard))
        return false;

    auto crop = table["camera"]["crop_px"];
    measured.crop.x = crop[0].value_or(-1);
    measured.crop.y = crop[1].value_or(-1);
    if (measured.crop.x < 0 || measured.crop.y < 0 ||
        measured.crop.x > Camera::Width - YoloDetector::InputSize ||
        measured.crop.y > Camera::Height - YoloDetector::InputSize)
        return false;

    auto game = table["game"];
    measured.humanRed = game["human_red"].value_or(true);
    measured.redToMove = game["red_to_move"].value_or(true);
    measured.skillLevel = std::clamp(game["skill_level"].value_or(20), 0, 20);
    measured.thinkMs = std::clamp(game["think_ms"].value_or(1000), 1, 10000);
    measured.engineDir = game["engine_dir"].value_or("third_party/pikafish/pikafish-2023-03-05");

    auto board = table["board"];
    if (!readCorner(board["red_left"], measured.redLeft) ||
        !readCorner(board["red_right"], measured.redRight) ||
        !readCorner(board["black_left"], measured.blackLeft))
        return false;

    cv::Point2d rowSpanPx = measured.redLeft.pixel - measured.blackLeft.pixel;
    cv::Point2d columnSpanPx = measured.redRight.pixel - measured.redLeft.pixel;
    if (rowSpanPx.cross(columnSpanPx) == 0)
        return false;

    raw = measured;
    return true;
}
} // namespace scara
