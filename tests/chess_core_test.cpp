#include "chess/chess.hpp"
#include <iostream>
using namespace scara;

int main()
{
    ChessGame game;
    Board before = Chess_initialBoard();
    Board after = before;
    Move pawn{6, 0, 5, 0};
    if (!Chess_reset(game, before, true, true)) return 1;
    if (game.startBoard != before || game.board != before || !game.moves.empty()) return 2;
    Board missingKing = before;
    missingKing[0][4] = '.';
    if (Chess_reset(game, missingKing, true, true) || game.startBoard != before) return 3;

    Chess_movePiece(after, pawn);
    Move move;
    if (!Chess_inferMove(before, after, {pawn}, move) || !Chess_isListed({pawn}, move)) return 4;
    if (Chess_inferMove(before, after, {}, move) || Chess_inferMove(before, after, {pawn,pawn}, move)) return 5;
    if (Chess_inferMove(before, before, {pawn}, move)) return 6;
    after[4][4] = 'p';
    if (Chess_inferMove(before, after, {pawn}, move)) return 7;

    before[5][0] = 'p';
    after = before;
    if (!Chess_reset(game, before, true, true)) return 8;
    Chess_movePiece(after, pawn);
    if (!Chess_inferMove(before, after, {pawn}, move)) return 8;
    Chess_commit(game, move);
    if (game.moves.size() != 1 || !Chess_isListed(game.moves, pawn) || game.redToMove ||
        game.startBoard != before || game.board != after) return 9;
    std::cout << "ordinary and capture inference, ambiguous board changes and numeric history\n";
}
