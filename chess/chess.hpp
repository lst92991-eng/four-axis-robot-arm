// 棋盘、数字走法和已经确认的棋谱。
#pragma once
#include <array>
#include <string>
#include <vector>

namespace scara
{
//---------棋盘与对局数据区---------
constexpr int Rows = 10;
constexpr int Columns = 9;

// 前七项是黑方，后七项是红方，顺序与识别类别一致。
constexpr char PieceSymbols[] = "kabnrcpKABNRCP";
using Board = std::array<std::array<char, Columns>, Rows>;

struct Move
{
    // 起点行号，黑方底线为第 0 行。
    int fromRow = -1;
    // 起点列号，从红方视角左到右。
    int fromCol = -1;
    // 终点行号。
    int toRow = -1;
    // 终点列号。
    int toCol = -1;
};

using MoveList = std::vector<Move>;

enum Result
{
    Playing,
    RedWon,
    BlackWon
};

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
Board Chess_initialBoard();
bool Chess_reset(ChessGame &game, const Board &board, bool redToMove, bool humanRed);
void Chess_movePiece(Board &board, const Move &move);
bool Chess_inferMove(const Board &before, const Board &after, const MoveList &legal, Move &move);
bool Chess_isListed(const MoveList &legal, const Move &move);
void Chess_commit(ChessGame &game, const Move &move);

//---------棋力引擎接口区---------
bool Engine_legalMoves(const std::string &engineDir, const ChessGame &game, MoveList &legal);
bool Engine_bestMove(const std::string &engineDir, const ChessGame &game, int skillLevel, int thinkMs, Move &best);
} // namespace scara
