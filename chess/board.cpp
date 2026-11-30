// 从实盘建立棋局，确认一手后更新数字棋谱。
#include "chess.hpp"
#include <string_view>

namespace scara
{
//---------开局区---------
Board Chess_initialBoard()
{
    // 依次摆黑方底线、炮和卒、空河界、红方兵、炮和底线。
    const char rows[Rows][Columns + 1] = {
        "rnbakabnr",
        ".........",
        ".c.....c.",
        "p.p.p.p.p",
        ".........",
        ".........",
        "P.P.P.P.P",
        ".C.....C.",
        ".........",
        "RNBAKABNR"
    };

    Board board{};
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            board[row][col] = rows[row][col];
        }
    }
    return board;
}

bool Chess_reset(ChessGame &game, const Board &board, bool redToMove, bool humanRed)
{
    // 开局必须有一将一帅，每个格子只能使用已知棋子或空格。
    int blackKingCount = 0;
    int redKingCount = 0;
    std::string_view symbols = PieceSymbols;

    for (const auto &row : board)
    {
        for (char piece : row)
        {
            bool empty = piece == '.';
            bool knownPiece = symbols.find(piece) != std::string_view::npos;
            if (!empty && !knownPiece)
                return false;

            if (piece == 'k')
                ++blackKingCount;
            if (piece == 'K')
                ++redKingCount;
        }
    }

    if (blackKingCount != 1 || redKingCount != 1)
        return false;

    // 初始盘面留给引擎重放，当前盘面随每一手更新。
    game.startBoard = board;
    game.board = board;
    game.moves.clear();
    game.redToMove = redToMove;
    game.humanRed = humanRed;
    game.result = Playing;
    return true;
}

//---------一手棋区---------
void Chess_movePiece(Board &board, const Move &move)
{
    // 棋子移到终点，起点清空。吃子时原来的终点棋子被覆盖。
    char piece = board[move.fromRow][move.fromCol];
    board[move.toRow][move.toCol] = piece;
    board[move.fromRow][move.fromCol] = '.';
}

bool Chess_isListed(const MoveList &legal, const Move &move)
{
    // 起点和终点都相同，才算引擎给出的同一手棋。
    int matches = 0;
    for (const Move &choice : legal)
    {
        bool sameSource = choice.fromRow == move.fromRow && choice.fromCol == move.fromCol;
        bool sameTarget = choice.toRow == move.toRow && choice.toCol == move.toCol;
        if (sameSource && sameTarget)
            ++matches;
    }
    return matches == 1;
}

bool Chess_inferMove(const Board &before, const Board &after, const MoveList &legal, Move &move)
{
    Move candidate;
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            char previousPiece = before[row][col];
            char currentPiece = after[row][col];
            if (previousPiece == currentPiece)
                continue;

            // 变空的格子是起点，出现新棋子的格子是终点。
            if (currentPiece == '.')
            {
                if (candidate.fromRow >= 0)
                    return false;

                candidate.fromRow = row;
                candidate.fromCol = col;
            }
            else
            {
                if (candidate.toRow >= 0)
                    return false;

                candidate.toRow = row;
                candidate.toCol = col;
            }
        }
    }

    if (candidate.fromRow < 0 || candidate.toRow < 0)
        return false;

    // 原起点的棋子必须出现在终点，且这一步只在合法表中出现一次。
    char sourcePiece = before[candidate.fromRow][candidate.fromCol];
    char targetPiece = after[candidate.toRow][candidate.toCol];
    if (sourcePiece != targetPiece)
        return false;

    if (!Chess_isListed(legal, candidate))
        return false;

    move = candidate;
    return true;
}

//---------确认与记谱区---------
void Chess_commit(ChessGame &game, const Move &move)
{
    // 实盘已确认，先保存走法，再更新盘面和行棋方。
    game.moves.push_back(move);
    Chess_movePiece(game.board, move);
    game.redToMove = !game.redToMove;
}
} // namespace scara
