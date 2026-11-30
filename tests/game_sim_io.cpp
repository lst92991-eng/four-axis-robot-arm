// 同一套 Game_run 和 Vision_readBoard，设备侧输入来自固定离线场景。
#include "app/game.hpp"
#include "models/xiangqi14-local-v3/postprocess.hpp"
#include "os/operator.hpp"
#include "os/uci_pipe.hpp"
#include "tests/sim_drive.hpp"
#include "vision/capture.hpp"
#include <deque>
#include <iostream>

namespace scara
{
static Geometry board;
static Board initial, landed, humanBoard;
static std::string scenario;
static ChessGame result;
static std::deque<std::string> replies;
static int reads=0, queries=0, closes=0;
static bool continued = true;
static int updates = 0;

bool Operator_prepare() { return true; }
bool Operator_confirmOpening(const Board &seen) { return seen == initial; }
Command Operator_read(const ChessGame &, const MoveList &, Move &)
{
    if (scenario == "human") return HandMoved;
    continued = false;
    return Quit;
}
bool Operator_running() { return continued; }
void Operator_show(const ChessGame &game) { result = game; ++updates; }
void Operator_note(const char *text) { std::cout << text << '\n'; }
void Camera_open() {}
void Camera_close() { ++closes; }
cv::Mat Camera_read() { return cv::Mat(ImageHeight,ImageWidth,CV_8UC3,cv::Scalar(0)); }
bool Yolo_open(std::string) { return true; }
void Yolo_close() {}
bool Yolo_run(const cv::Mat &, cv::Point, std::vector<Detection> &pieces)
{
    // 开局和搬棋前各 3 帧，之后交付独立给定的落点盘面。
    const Board &seen = reads < 6 || scenario == "landing" ? initial : reads < 9 ? landed : humanBoard;
    ++reads;
    for (int row=0; row<Rows; ++row)
        for (int col=0; col<Columns; ++col)
        {
            char piece = seen[row][col];
            if (piece == '.') continue;
            cv::Point2d p = board.cell[row][col].pixel;
            int label = int(std::string(PieceSymbols).find(piece));
            pieces.push_back({label,0.95,{p.x-3,p.y-3,6,6}});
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
            replies.push_back("a3a4: 1"); replies.push_back("Nodes searched: 1");
        }
        else if (queries == 2 && scenario == "human")
        {
            replies.push_back("a6a5: 1"); replies.push_back("Nodes searched: 1");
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
    if (argc != 3 || !Site_load(argv[1], site)) return 2;
    scenario = argv[2];
    board = site.board;
    initial = Chess_initialBoard();
    if (scenario == "capture") initial[5][0] = 'p';
    landed = initial;
    Chess_movePiece(landed,{6,0,5,0});
    humanBoard = landed;
    Chess_movePiece(humanBoard, {3,0,4,0});
    Sim_reset();
    simPose.xy = site.observe;
    if (scenario == "drive") simFailWithPiece = true;
    int code = Game_run(argv[1], "test-model");
    if (!simStopped || simHolding || !closes) return 3;
    if (scenario == "lose") return code == 0 && result.result == BlackWon && result.history.empty() ? 0 : 5;

    int grips=0;
    for (const SimMove &step : simMoves)
    {
        if (step.kind == 'x' && step.pose.zDeg != site.heights.travelDeg) return 7;
        if (step.kind == '+') ++grips;
    }
    if (scenario == "landing" || scenario == "drive")
        return code == 1 && updates == 0 && result.history.empty() && grips == 1 ? 0 : 4;
    if (scenario == "human")
        return code == 0 && result.result == BlackWon && result.history == "a3a4 a6a5" &&
               result.board == humanBoard && grips == 1 ? 0 : 6;
    if (code != 0 || result.result != RedWon || result.history != "a3a4" || result.board != landed) return 7;
    if (grips != (scenario == "capture" ? 2 : 1)) return 8;
    return 0;
}
