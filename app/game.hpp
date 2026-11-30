#pragma once
#include "site.hpp"

namespace scara
{
//---------操作与显示接口区---------
bool Operator_prepare();
bool Operator_confirmOpening(const Board &board);
bool Operator_waitHuman();
void Operator_show(const ChessGame &game);
void Operator_note(const char *message);

//---------对局接口区---------
int Game_run(const std::string &installation, const std::string &model);
bool Game_close();
} // namespace scara
