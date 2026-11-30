// 终端暂代扩展板的确认键、退出键和屏幕。
#include "game.hpp"
#include <iostream>

namespace scara
{
//---------确认与退出键区---------
static bool readConfirm()
{
    std::string input;
    while (std::getline(std::cin, input))
    {
        if (input.empty())
            return true;

        if (input == "quit")
            return false;

        std::cout << "回车确认，输入 quit 退出。\n" << std::flush;
    }
    return false;
}

bool Operator_prepare()
{
    std::cout << "确认棋盘区域畅通，回车回观察位，quit 退出。\n" << std::flush;
    return readConfirm();
}

bool Operator_confirmOpening(const Board &board)
{
    for (const auto &row : board)
    {
        std::string pieces(row.begin(), row.end());
        std::cout << pieces << '\n';
    }
    std::cout << "核对开局盘面，回车确认，quit 退出。\n" << std::flush;
    return readConfirm();
}

bool Operator_waitHuman()
{
    std::cout << "请在实盘走子，移开手后回车确认，quit 退出。\n" << std::flush;
    return readConfirm();
}

//---------棋谱与提示显示区---------
void Operator_show(const ChessGame &game)
{
    // 显示的棋谱沿用程序内部的数字行列。
    std::cout << "棋谱";
    for (const Move &move : game.moves)
    {
        std::cout << " (" << move.fromRow << ',' << move.fromCol << ")→("
                  << move.toRow << ',' << move.toCol << ')';
    }
    std::cout << '\n';

    if (game.result == RedWon)
        std::cout << "红胜\n";

    if (game.result == BlackWon)
        std::cout << "黑胜\n";
}

void Operator_note(const char *message)
{
    std::cerr << message << '\n';
}
} // namespace scara
