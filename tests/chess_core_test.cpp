#include "chess/chess.hpp"
#include <iostream>
using namespace scara;

int main()
{
    ChessGame game;
    Board before = Chess_initialBoard(), after = before;
    Move pawn;
    if (!Chess_reset(game, before, true, true) || !Chess_parseUci("a3a4", pawn)) return 1;
    if (Chess_toUci(pawn) != "a3a4" || Chess_toFen(before, true) != game.baseFen) return 2;
    if (Chess_parseUci("a3j4", pawn) || !Chess_parseUci("a3a4", pawn)) return 3;

    Chess_movePiece(after, pawn);
    Move move;
    if (!Chess_inferMove(before, after, {pawn}, move) || Chess_toUci(move) != "a3a4") return 4;
    if (Chess_inferMove(before, after, {}, move) || Chess_inferMove(before, after, {pawn,pawn}, move)) return 5;
    if (Chess_inferMove(before, before, {pawn}, move)) return 6;
    after[4][4] = 'p';
    if (Chess_inferMove(before, after, {pawn}, move)) return 7;

    before[5][0] = 'p';
    after = before;
    Chess_movePiece(after, pawn);
    if (!Chess_inferMove(before, after, {pawn}, move)) return 8;
    Chess_commit(game, move);
    if (game.history != "a3a4" || game.redToMove || game.board[5][0] != 'P') return 9;
    std::cout << "ordinary and capture inference, illegal/ambiguous board changes and notation\n";
}
