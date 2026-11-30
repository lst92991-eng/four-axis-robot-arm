// 当前用终端接收操作。扩展板到位后在这里接入按键和屏幕。
#include "game.hpp"
#include <iostream>

namespace scara
{
//---------开局确认区---------
bool Operator_prepare()
{
    std::cout << "确认棋盘区域畅通，回车回观察位，quit 退出。\n" << std::flush;
    std::string input;
    return std::getline(std::cin, input) && input.empty();
}

bool Operator_confirmOpening(const Board &board)
{
    for (const auto &rank : board) std::cout << std::string(rank.begin(), rank.end()) << '\n';
    std::cout << "核对开局盘面，回车确认。\n" << std::flush;
    std::string input;
    return std::getline(std::cin, input) && input.empty();
}

//---------回合操作区---------
Command Operator_read(const ChessGame &, const MoveList &, Move &move)
{
    std::cout << "手走后回车，也可输入 UCI 走法、resign、draw 或 quit。\n" << std::flush;
    std::string text;

    // 终端关闭或输入 quit 时，交给对局循环收尾。
    if (!std::getline(std::cin, text) || text == "quit") return Quit;
    if (text.empty()) return HandMoved;
    if (text == "resign") return Resign;
    if (text == "draw") return AgreeDraw;
    Chess_parseUci(text, move);
    return Select;
}

//---------结果显示区---------
void Operator_show(const ChessGame &game) { std::cout << "棋谱 " << game.history << " 局面 " << game.result << '\n'; }

void Operator_note(const char *message) { std::cerr << message << '\n'; }
} // namespace scara
