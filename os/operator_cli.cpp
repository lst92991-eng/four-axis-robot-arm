// 原生对局的终端输入。设备信号与阻塞查询留在平台层。
#include "operator.hpp"
#include <csignal>
#include <iostream>
#include <poll.h>
#include <unistd.h>

namespace scara
{
static volatile std::sig_atomic_t running = 1;
static void quit(int) { running = 0; }

static bool readText(std::string &line)
{
    pollfd in{STDIN_FILENO, POLLIN, 0};
    while (running)
    {
        int ready = poll(&in, 1, 100);
        if (ready == 0) continue;
        if (ready < 0 || !std::getline(std::cin, line)) break;
        if (line == "quit") break;
        return true;
    }
    running = 0;
    return false;
}

bool Operator_prepare()
{
    std::signal(SIGINT, quit);
    std::signal(SIGTERM, quit);
    std::cout << "确认棋盘区域畅通，回车回观察位，quit 退出。\n" << std::flush;
    std::string input;
    return readText(input) && input.empty();
}

bool Operator_confirmOpening(const Board &board)
{
    for (const auto &rank : board) std::cout << std::string(rank.begin(), rank.end()) << '\n';
    std::cout << "核对开局盘面，回车确认。\n" << std::flush;
    std::string input;
    return readText(input) && input.empty();
}

Command Operator_read(const ChessGame &, const MoveList &, Move &move)
{
    std::cout << "手走后回车，也可输入 UCI 走法、resign、draw 或 quit。\n" << std::flush;
    std::string text;
    if (!readText(text)) return Quit;
    if (text.empty()) return HandMoved;
    if (text == "resign") return Resign;
    if (text == "draw") return AgreeDraw;
    Chess_parseUci(text, move);
    return Select;
}

bool Operator_running() { return running != 0; }
void Operator_show(const ChessGame &game) { std::cout << "棋谱 " << game.history << " 局面 " << game.result << '\n'; }
void Operator_note(const char *message) { std::cerr << message << '\n'; }
}
