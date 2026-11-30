// 棋盘、走法与已确认棋谱。
#pragma once
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace scara
{
//---------棋盘与对局数据区---------
constexpr int Rows = 10, Columns = 9;
constexpr char PieceSymbols[] = "kabnrcpKABNRCP";
using Board = std::array<std::array<char, Columns>, Rows>;
struct Move { int fromRow = -1, fromCol = -1, toRow = -1, toCol = -1; };
using MoveList = std::vector<Move>;
enum Result { Playing, RedWon, BlackWon, Draw };
struct ChessGame
{
    Board board{};
    bool redToMove = true, humanRed = true;
    Result result = Playing;
    std::string baseFen, history;
};

//---------棋盘操作区---------
Board Chess_initialBoard();
bool Chess_reset(ChessGame &game, const Board &board, bool redToMove, bool humanRed);
void Chess_movePiece(Board &board, const Move &move);
bool Chess_inferMove(const Board &before, const Board &after, const MoveList &legal, Move &move);
bool Chess_isListed(const MoveList &legal, const Move &move);
void Chess_commit(ChessGame &game, const Move &move);

//---------引擎文字格式区---------
bool Chess_parseUci(std::string_view text, Move &move);
std::string Chess_toUci(const Move &move);
std::string Chess_toFen(const Board &board, bool redToMove);
}
