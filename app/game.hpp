#pragma once
#include "site.hpp"
namespace scara
{
bool Game_open(const SiteConfig &site, const std::string &model, ChessGame &game);
bool Game_playTurn(const SiteConfig &site, const std::string &model, ChessGame &game);
bool Game_close();
int Game_run(const std::string &installation, const std::string &model);
}
