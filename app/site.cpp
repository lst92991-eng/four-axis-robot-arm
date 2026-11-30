// 由实测电机角算出三点毫米，再预算整张格点目标。
#include "site.hpp"
#include "vision/capture.hpp"
#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace scara
{
//---------标定数据读取区---------
using Node = toml::node_view<const toml::node>;
static bool readNumber(Node node, double &value)
{
    auto number = node.value<double>();
    if (!number || !std::isfinite(*number)) return false;
    value = *number;
    return true;
}

static bool readJoints(Node node, JointTarget &joints)
{
    return readNumber(node[0], joints.j2Deg) && readNumber(node[1], joints.j3Deg);
}

static bool readCorner(Node node, const ArmModel &arm, BoardPoint &point)
{
    // 每组三点记录由原图像素和对中时的驱动角组成。
    JointTarget joints;
    if (!readNumber(node[0], point.pixel.x) || !readNumber(node[1], point.pixel.y) ||
        !readNumber(node[2], joints.j2Deg) || !readNumber(node[3], joints.j3Deg)) return false;
    point.xy = Arm_forward(arm, joints);
    return true;
}

//---------安装表与格点生成区---------
bool Site_load(const std::string &path, SiteConfig &site)
{
    std::ifstream input(std::filesystem::u8path(path));
    auto parsed = toml::parse(input, path);
    if (!parsed) return false;
    const auto &table = parsed.table();
    auto arm = table["arm"], z = table["z"], motion = table["motion"], game = table["game"];

    // 读取连杆长度、传动比和同点的两组驱动角。
    if (!readNumber(arm["upper_mm"], site.arm.upperMm) ||
        !readNumber(arm["forearm_mm"], site.arm.forearmMm) ||
        !readNumber(arm["j3_ratio"], site.arm.j3Ratio)) return false;
    site.arm.j2Ratio = 0;
    if (arm["j2_ratio"] && !readNumber(arm["j2_ratio"], site.arm.j2Ratio)) return false;
    JointTarget left, right;
    if (!readJoints(arm["dual_left_deg"], left) || !readJoints(arm["dual_right_deg"], right) ||
        !Arm_calibrate(site.arm, left, right)) return false;

    // 放子高度缺省沿用贴子高度。横移高度必须高于两者。
    WorkHeights &heights = site.heights;
    if (!readNumber(z["touch_deg"], heights.pickupDeg) ||
        !readNumber(z["travel_deg"], heights.travelDeg)) return false;
    heights.releaseDeg = heights.pickupDeg;
    if (z["release_deg"] && !readNumber(z["release_deg"], heights.releaseDeg)) return false;
    heights.gripMs = z["grip_ms"].value_or(420);
    if (heights.travelDeg <= heights.pickupDeg || heights.travelDeg <= heights.releaseDeg ||
        heights.gripMs < 0) return false;

    auto speed = motion["speed_deg_s"];
    if (!readNumber(speed[0], site.speed.zDegS) || !readNumber(speed[1], site.speed.j2DegS) ||
        !readNumber(speed[2], site.speed.j3DegS)) return false;
    if (site.speed.zDegS <= 0 || site.speed.zDegS > 4800 ||
        site.speed.j2DegS <= 0 || site.speed.j2DegS > 1440 ||
        site.speed.j3DegS <= 0 || site.speed.j3DegS > 1440) return false;
    if (!readJoints(motion["observe_deg"], site.observe) ||
        !readJoints(motion["discard_deg"], site.discard)) return false;

    // 裁剪框用原图坐标，思考时间用毫秒。
    auto crop = table["camera"]["crop_px"];
    site.crop = {crop[0].value_or(-1), crop[1].value_or(-1)};
    if (site.crop.x < 0 || site.crop.y < 0 || site.crop.x > ImageWidth - YoloSize ||
        site.crop.y > ImageHeight - YoloSize) return false;
    site.humanRed = game["human_red"].value_or(true);
    site.redToMove = game["red_to_move"].value_or(true);
    site.skillLevel = std::clamp(game["skill_level"].value_or(20), 0, 20);
    site.thinkMs = std::clamp(game["think_ms"].value_or(1000), 1, 10000);
    site.engineDir = game["engine_dir"].value_or("engine/pikafish-2023-03-05");

    BoardPoint redLeft, redRight, blackLeft;
    if (!readCorner(table["board"]["red_left"], site.arm, redLeft) ||
        !readCorner(table["board"]["red_right"], site.arm, redRight) ||
        !readCorner(table["board"]["black_left"], site.arm, blackLeft)) return false;
    // 三个点共线时，无法从相机像素反查格点的行列。
    double pixelArea = (redRight.pixel - redLeft.pixel).cross(blackLeft.pixel - redLeft.pixel);
    if (pixelArea == 0) return false;
    site.board = Geometry_calibrate(redLeft, redRight, blackLeft);

    // 棋盘中心给出大臂的正前方，换肘经过这个方向上的伸直位。
    cv::Point2d center = (blackLeft.xy + redRight.xy) / 2;
    site.arm.forwardRad = std::atan2(center.y, center.x);
    site.arm.transferPose = {site.arm.forwardRad * (180.0 / CV_PI) / site.arm.j2Ratio, site.arm.j3StraightDeg};
    cv::Point2d discardOffset = Arm_forward(site.arm, site.discard) - blackLeft.xy;
    site.discardSide = Geometry_boardSide(Geometry_gridPoint(discardOffset, site.board.rowStep.xy, site.board.columnStep.xy));
    if (site.discardSide == cv::Point{}) return false;

    // 在开局前把 90 个基座坐标换算成驱动角。
    for (int row = 0; row < Rows; ++row)
        for (int col = 0; col < Columns; ++col)
            if (!Arm_inverse(site.arm, site.board.cell[row][col].xy, site.cells[row][col])) return false;
    return true;
}
} // namespace scara
