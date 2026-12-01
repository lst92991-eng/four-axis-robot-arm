// 同一套 Game_run 和 Vision_readBoard，设备侧实体类方法由固定离线场景提供。
#include "app/game.hpp"
#include "third_party/rknn_yolo/postprocess.hpp"
#include "third_party/pikafish/uci_pipe.hpp"
#include "test/sim_drive.hpp"
#include "vision/capture.hpp"
#include <deque>
#include <iostream>

namespace scara
{
static BoardGeometry board;
static Board initial, landed, humanBoard;
static std::string scenario;
static ChessGame result;
static std::deque<std::string> replies;
static int reads = 0, queries = 0, opens = 0, closes = 0, modelOpens = 0, modelCloses = 0;
static bool cameraActive = false, modelActive = false;
static int updates = 0;

bool Operator::prepare() { return true; }
bool Operator::confirmOpening(const Board &seen) { return seen == initial; }
bool Operator::waitHuman() { return scenario == "human"; }
void Operator::show(const ChessGame &game) { result = game; ++updates; }
void Operator::note(const char *text) { std::cout << text << '\n'; }

Camera::~Camera() { close(); }
bool Camera::open() { cameraActive = true; ++opens; return true; }
void Camera::close() { if (cameraActive) { cameraActive = false; ++closes; } }
cv::Mat Camera::read() { return cv::Mat(Camera::Height, Camera::Width, CV_8UC3, cv::Scalar(0)); }

YoloDetector::~YoloDetector() { close(); }
bool YoloDetector::open(std::string) { modelActive = true; ++modelOpens; return true; }
void YoloDetector::close() { if (modelActive) { modelActive = false; ++modelCloses; } }
bool YoloDetector::run(const cv::Mat &, cv::Point, std::vector<Detection> &pieces)
{
    // 开局和搬棋前各 3 帧，之后交付独立给定的落点盘面。
    const Board &seen = reads < 6 || scenario == "landing" ? initial : reads < 9 ? landed : humanBoard;
    ++reads;
    for (int row = 0; row < Rows; ++row)
        for (int col = 0; col < Columns; ++col)
        {
            char piece = seen[row][col];
            if (piece == '.') continue;
            cv::Point2d p = board.at(row, col).pixel;
            int label = int(std::string(PieceSymbols).find(piece));
            pieces.push_back({label, 0.95, {p.x - 3, p.y - 3, 6, 6}});
        }
    if (scenario == "capture" && reads > 6)
    {
        // 模拟被吃棋仍在原图内，位于行 5、列 9.25 的弃子处。
        cv::Point2d cell = board.at(5, 8).pixel;
        cv::Point2d step = cell - board.at(5, 7).pixel;
        cv::Point2d discard = cell + 1.25 * step;
        pieces.push_back({6, 0.95, {discard.x - 3, discard.y - 3, 6, 6}});
    }
    return true;
}

bool UciPipe_open(const std::string &) { return true; }
bool UciPipe_write(const std::string &line, int)
{
    if (line == "uci\n") replies.push_back("uciok");
    if (line.find("isready") != std::string::npos) replies.push_back("readyok");
    if (line.find("go perft 1") != std::string::npos)
    {
        ++queries;
        if (queries == 1 && scenario != "lose")
        {
            replies.push_back("a3a4: 1");
            replies.push_back("Nodes searched: 1");
        }
        else if (queries == 2 && (scenario == "human" || scenario == "quit"))
        {
            replies.push_back("a6a5: 1");
            replies.push_back("Nodes searched: 1");
        }
        else replies.push_back("Nodes searched: 0");
    }
    if (line.find("go movetime") != std::string::npos) replies.push_back("bestmove a3a4");
    return true;
}
bool UciPipe_readLine(std::string &line)
{
    if (replies.empty()) return false;
    line = replies.front();
    replies.pop_front();
    return true;
}
void UciPipe_close() { replies.clear(); }
} // namespace scara

int main(int argc, char **argv)
{
    using namespace scara;
    SiteConfig site;
    if (argc != 3 || !site.load(argv[1])) return 2;
    scenario = argv[2];
    board = site.board;
    initial = ChessGame::initialBoard();
    if (scenario == "capture") initial[5][0] = 'p';
    landed = initial;
    ChessGame::movePiece(landed, {6, 0, 5, 0});
    humanBoard = landed;
    ChessGame::movePiece(humanBoard, {3, 0, 4, 0});
    Sim_reset();
    simPose.xy = site.observe;
    if (scenario == "drive") simFailWithPiece = true;
    int code = Game_run(argv[1], "test-model");
    if (!simStopped || simHolding || opens != 1 || closes != 1 || modelOpens != 1 || modelCloses != 1) return 3;
    if (scenario == "lose") return code == 0 && result.result() == BlackWon && result.moves().empty() ? 0 : 5;

    int grips = 0, placements = 0;
    for (size_t i = 0; i < simMoves.size(); ++i)
    {
        const SimMove &step = simMoves[i];
        if (step.kind == 'x' && step.pose.zDeg != site.heights.travelDeg) return 7;
        if (step.kind == '+') ++grips;

        // 取子等待或放子断电的下一条命令必须抬回搬运高度。
        bool atRelease = step.kind == '-' && step.pose.zDeg == site.heights.releaseDeg;
        if (atRelease) ++placements;
        if (scenario != "drive" && (step.kind == 'w' || atRelease))
        {
            if (i + 1 == simMoves.size() || simMoves[i + 1].kind != 'z' ||
                simMoves[i + 1].pose.zDeg != site.heights.travelDeg) return 9;
        }
    }
    if (scenario == "landing" || scenario == "drive")
        return code == 1 && updates == 0 && result.moves().empty() && grips == 1 ? 0 : 4;
    if (scenario == "quit")
        return code == 0 && updates == 1 && queries == 2 && result.result() == Playing &&
               result.moves().size() == 1 && ChessGame::isListed(result.moves(), {6, 0, 5, 0}) && grips == 1 && placements == 1 ? 0 : 10;
    if (scenario == "human")
        return code == 0 && result.result() == BlackWon && result.moves().size() == 2 &&
               ChessGame::isListed({result.moves()[0]}, {6, 0, 5, 0}) &&
               ChessGame::isListed({result.moves()[1]}, {3, 0, 4, 0}) &&
               result.board() == humanBoard && grips == 1 && placements == 1 ? 0 : 6;
    if (code != 0 || result.result() != RedWon || result.moves().size() != 1 ||
        !ChessGame::isListed(result.moves(), {6, 0, 5, 0}) || result.board() != landed) return 7;
    if (grips != (scenario == "capture" ? 2 : 1) || placements != 1) return 8;
    return 0;
}
