#include "chess/chess.hpp"
#include "third_party/pikafish/uci_pipe.hpp"
#include <iostream>
using namespace scara;

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 3) return 1;

    ChessGame game;
    MoveList legal;
    Move choice;
    if (argc == 3)
    {
        // 握手失败后必须关闭管道，清空调用前的输出。
        legal.push_back({6, 0, 5, 0});
        if (Engine_legalMoves(argv[1], game, legal)) return 3;
        if (UciPipe_write("isready\n") || !legal.empty()) return 4;
        return 0;
    }

    if (!Chess_reset(game, Chess_initialBoard(), true, false)) return 2;
    if (!Engine_legalMoves(argv[1], game, legal) || UciPipe_write("isready\n")) return 2;
    if (!Engine_bestMove(argv[1], game, 12, 100, choice) || UciPipe_write("isready\n")) return 2;
    if (legal.size() != 1 || !Chess_isListed(legal, choice) || !Chess_isListed({{6, 0, 5, 0}}, choice)) return 2;

    Chess_commit(game, choice);
    if (!Engine_legalMoves(argv[1], game, legal) || !Chess_isListed(legal, {3, 0, 4, 0})) return 5;
    Chess_commit(game, {3, 0, 4, 0});
    if (!Engine_legalMoves(argv[1], game, legal) || !Chess_isListed(legal, {6, 2, 5, 2})) return 8;
    if (!Chess_reset(game, Chess_initialBoard(), false, true)) return 6;
    if (!Engine_legalMoves(argv[1], game, legal) || !Chess_isListed(legal, {3, 0, 4, 0})) return 6;
    Chess_commit(game, {3, 0, 4, 0});
    if (!Engine_legalMoves(argv[1], game, legal) || !Chess_isListed(legal, {6, 0, 5, 0})) return 7;
    std::cout << "independent UCI sessions, correct starting side and whole numeric history\n";
}
