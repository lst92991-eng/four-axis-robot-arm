#pragma once
#include "chess/chess.hpp"

namespace scara
{
enum Command { HandMoved, Select, Resign, AgreeDraw, Quit };
bool Operator_prepare();
bool Operator_running();
int Runtime_run(const std::string &installation, const std::string &model);
bool Operator_confirmOpening(const Board &board);
Command Operator_read(const ChessGame &game, const MoveList &legal, Move &move);
void Operator_show(const ChessGame &game);
void Operator_note(const char *message);
}
