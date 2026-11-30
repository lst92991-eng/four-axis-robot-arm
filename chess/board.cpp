// 从实盘建立棋局，已确认的一手才写进棋谱。
#include "chess.hpp"
#include <algorithm>

namespace scara
{
//---------开局区---------
Board Chess_initialBoard()
{
    const char *rows[] = {"rnbakabnr", ".........", ".c.....c.", "p.p.p.p.p",
                          ".........", ".........", "P.P.P.P.P", ".C.....C.", ".........", "RNBAKABNR"};
    Board board{};
    for (int row = 0; row < Rows; ++row) std::copy_n(rows[row], Columns, board[row].begin());
    return board;
}

bool Chess_reset(ChessGame &game, const Board &board, bool redToMove, bool humanRed)
{
    // 交给引擎的开局盘面需要一将一帅。
    int blackKing = 0, redKing = 0;
    for (const auto &row : board)
        for (char piece : row)
        {
            if (piece != '.' && std::string_view(PieceSymbols).find(piece) == std::string_view::npos) return false;
            blackKing += piece == 'k';
            redKing += piece == 'K';
        }
    if (blackKing != 1 || redKing != 1) return false;
    game = {board, redToMove, humanRed, Playing, Chess_toFen(board, redToMove), {}};
    return true;
}

//---------一手棋区---------
void Chess_movePiece(Board &board, const Move &move)
{
    board[move.toRow][move.toCol] = board[move.fromRow][move.fromCol];
    board[move.fromRow][move.fromCol] = '.';
}

bool Chess_isListed(const MoveList &legal, const Move &move)
{
    int matches = 0;
    for (const Move &choice : legal)
        if (choice.fromRow == move.fromRow && choice.fromCol == move.fromCol &&
            choice.toRow == move.toRow && choice.toCol == move.toCol) ++matches;
    return matches == 1;
}

bool Chess_inferMove(const Board &before, const Board &after, const MoveList &legal, Move &move)
{
    Move candidate;
    for (int row = 0; row < Rows; ++row)
        for (int col = 0; col < Columns; ++col)
        {
            if (before[row][col] == after[row][col]) continue;
            // 变空的是起点，出现棋子的是终点。每类仅允许一格。
            if (after[row][col] == '.')
            {
                if (candidate.fromRow >= 0) return false;
                candidate.fromRow = row;
                candidate.fromCol = col;
            }
            else
            {
                if (candidate.toRow >= 0) return false;
                candidate.toRow = row;
                candidate.toCol = col;
            }
        }

    if (candidate.fromRow < 0 || candidate.toRow < 0) return false;
    if (before[candidate.fromRow][candidate.fromCol] != after[candidate.toRow][candidate.toCol]) return false;
    if (!Chess_isListed(legal, candidate)) return false;
    move = candidate;
    return true;
}

//---------确认与记谱区---------
void Chess_commit(ChessGame &game, const Move &move)
{
    // 落点已确认，再更新盘面、追加棋谱并换边。
    Chess_movePiece(game.board, move);
    if (!game.history.empty()) game.history += ' ';
    game.history += Chess_toUci(move);
    game.redToMove = !game.redToMove;
}
} // namespace scara
