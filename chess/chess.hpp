// 棋盘、数字走法和已经确认的棋谱。
#pragma once
#include <array>
#include <string>
#include <vector>

namespace scara
{
//---------棋盘与对局数据区---------
// 棋盘有 10 行，行号 0 从黑方底线起算，行号 9 是红方底线。
constexpr int Rows = 10;
// 棋盘有 9 列，列号 0～8 按红方视角从左向右。
constexpr int Columns = 9;

// 前七项是黑方，后七项是红方，顺序与识别类别一致。
constexpr char PieceSymbols[] = "kabnrcpKABNRCP";
// 视觉与棋局共用的字符盘面，按 [行][列] 访问，'.' 为空位。
using Board = std::array<std::array<char, Columns>, Rows>;

// 数字行列形式的一手棋，供实盘差分、引擎和取放查表共用。
struct Move
{
    // 起点行号，黑方底线为第 0 行。
    int fromRow = -1;
    // 起点列号，从红方视角左到右。
    int fromCol = -1;
    // 终点行号，同样从黑方底线起算。
    int toRow = -1;
    // 终点列号，同样按红方视角从左向右。
    int toCol = -1;
};

// 有序的数字走法列表，用于本手合法表或按时间保存的棋谱。
using MoveList = std::vector<Move>;

// 对局当前的进度或胜负，供回合循环与操作员显示使用。
enum Result
{
    // 对局尚未结束，可以继续走棋。
    Playing,
    // 红方胜，黑方没有合法着法。
    RedWon,
    // 黑方胜，红方没有合法着法。
    BlackWon
};

// 保存已确认的实盘和走法历史，供对局推进与引擎重放。
struct ChessGame
{
    // 开局确认时的 10 × 9 实盘。
    Board startBoard{};
    // 最后一手确认后的 10 × 9 实盘。
    Board board{};
    // 已确认的每一步，按数字行列保存。
    MoveList moves;
    // 当前是否轮到红方走。
    bool redToMove = true;
    // 玩家是否执红方。
    bool humanRed = true;
    // 进行中、红胜或黑胜。
    Result result = Playing;
};

//---------棋盘操作区---------
// 按标准开局摆好双方棋子，返回以黑方底线为第 0 行的 10×9 字符盘面。
Board Chess_initialBoard();
// 用实盘 board、先手颜色和玩家执色初始化 game。棋子编码有效且一将一帅时返回 true，否则返回 false。
bool Chess_reset(ChessGame &game, const Board &board, bool redToMove, bool humanRed);
// 按已确认的数字走法修改传入盘面。棋子移到终点并清空起点，吃子时覆盖终点原棋。
void Chess_movePiece(Board &board, const Move &move);
// 比较手走前后两盘。恰好有一组起终点且在 legal 中唯一匹配时写入 move 并返回 true，否则返回 false。
bool Chess_inferMove(const Board &before, const Board &after, const MoveList &legal, Move &move);
// 比较起点、终点的四个行列值。move 在 legal 中恰好出现一次返回 true，缺失或重复返回 false。
bool Chess_isListed(const MoveList &legal, const Move &move);
// 实盘确认后将 move 追加到 game 的数字棋谱，更新当前盘面并交给另一方行棋。
void Chess_commit(ChessGame &game, const Move &move);

//---------棋力引擎接口区---------
// 在 engineDir 启动 Pikafish，以 game 重放局面。查询成功写入 legal 并返回 true，空表表示无合法着法，查询失败返回 false。
bool Engine_legalMoves(const std::string &engineDir, const ChessGame &game, MoveList &legal);
// 用 engineDir 中的引擎按棋力等级和毫秒预算搜索 game。得到可解析的应手时写入 best 并返回 true，失败返回 false。
bool Engine_bestMove(const std::string &engineDir, const ChessGame &game, int skillLevel, int thinkMs, Move &best);
} // namespace scara
