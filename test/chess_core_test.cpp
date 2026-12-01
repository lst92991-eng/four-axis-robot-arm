#include "chess/chess.hpp"
#include <iostream>
using namespace scara;

int main()
{
    ChessGame game;
    Board before = ChessGame::initialBoard();
    Board after = before;
    Move pawn{6, 0, 5, 0};
    if (!game.reset(before, true, true)) return 1;
    if (game.startBoard() != before || game.board() != before || !game.moves().empty()) return 2;
    Board missingKing = before;
    missingKing[0][4] = '.';
    if (game.reset(missingKing, true, true) || game.startBoard() != before) return 3;

    ChessGame::movePiece(after, pawn);
    Move move;
    if (!ChessGame::inferMove(before, after, {pawn}, move) || !ChessGame::isListed({pawn}, move)) return 4;
    if (ChessGame::inferMove(before, after, {}, move) || ChessGame::inferMove(before, after, {pawn, pawn}, move)) return 5;
    if (ChessGame::inferMove(before, before, {pawn}, move)) return 6;
    after[4][4] = 'p';
    if (ChessGame::inferMove(before, after, {pawn}, move)) return 7;

    before[5][0] = 'p';
    after = before;
    if (!game.reset(before, true, true)) return 8;
    ChessGame::movePiece(after, pawn);
    if (!ChessGame::inferMove(before, after, {pawn}, move)) return 8;
    game.commit(move);
    if (game.moves().size() != 1 || !ChessGame::isListed(game.moves(), pawn) || game.redToMove() ||
        game.startBoard() != before || game.board() != after) return 9;
    std::cout << "ordinary and capture inference, ambiguous board changes and numeric history\n";
}
