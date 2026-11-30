#pragma once
#include "chess.hpp"
namespace scara
{
bool Engine_open(const std::string &directory, int skillLevel);
bool Engine_legalMoves(const ChessGame &game, MoveList &legal);
bool Engine_bestMove(const ChessGame &game, int thinkMs, Move &best);
void Engine_close();
}
