#include "chess/engine.hpp"
#include "engine/uci_pipe.hpp"
#include <iostream>
using namespace scara;
int main(int argc, char **argv)
{
    if (argc == 3)
    {
        // 引擎进程仍在，但故意不给 uciok，验证超时后管道立即关闭。
        if (Engine_open(argv[1], 20)) return 3;
        if (UciPipe_write("isready\n")) return 4;
        return 0;
    }
    if (argc != 2) return 1;

    ChessGame game;
    MoveList legal;
    Move choice;
    bool ok = Chess_reset(game, Chess_initialBoard(), true, false) &&
              Engine_open(argv[1], 20) && Engine_legalMoves(game, legal) &&
              Engine_bestMove(game, 100, choice);
    Engine_close();
    if (!ok || legal.size()!=1 || !Chess_isListed(legal, choice) || Chess_toUci(choice)!="a3a4") return 2;
    std::cout << "native pipe UCI handshake, legal moves and bestmove\n";
}
