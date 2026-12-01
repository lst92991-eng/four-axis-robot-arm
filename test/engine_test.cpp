#include "chess/chess.hpp"
#include "third_party/pikafish/uci_pipe.hpp"
#include <iostream>
using namespace scara;

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 3) return 1;

    ChessGame game;
    ChessEngine engine;
    engine.configure(argv[1], 12, 100);
    MoveList legal;
    Move choice;
    if (argc == 3)
    {
        // 握手失败后必须关闭管道，清空调用前的输出。
        legal.push_back({6, 0, 5, 0});
        if (engine.legalMoves(game, legal)) return 3;
        if (UciPipe_write("isready\n") || !legal.empty()) return 4;
        return 0;
    }

    if (!game.reset(ChessGame::initialBoard(), true, false)) return 2;
    if (!engine.legalMoves(game, legal) || UciPipe_write("isready\n")) return 2;
    if (!engine.bestMove(game, choice) || UciPipe_write("isready\n")) return 2;
    if (legal.size() != 1 || !ChessGame::isListed(legal, choice) || !ChessGame::isListed({{6, 0, 5, 0}}, choice)) return 2;

    game.commit(choice);
    if (!engine.legalMoves(game, legal) || !ChessGame::isListed(legal, {3, 0, 4, 0})) return 5;
    game.commit({3, 0, 4, 0});
    if (!engine.legalMoves(game, legal) || !ChessGame::isListed(legal, {6, 2, 5, 2})) return 8;
    if (!game.reset(ChessGame::initialBoard(), false, true)) return 6;
    if (!engine.legalMoves(game, legal) || !ChessGame::isListed(legal, {3, 0, 4, 0})) return 6;
    game.commit({3, 0, 4, 0});
    if (!engine.legalMoves(game, legal) || !ChessGame::isListed(legal, {6, 0, 5, 0})) return 7;
    std::cout << "independent UCI sessions, correct starting side and whole numeric history\n";
}
