// 终端暂代扩展板的确认键、退出键和屏幕。
#include "game.hpp"
#include <iostream>

namespace scara
{
//---------确认与退出键区---------
// 读取一行终端输入。回车确认返回 true，quit 或 EOF 返回 false，其他输入留在当前提示。
static bool readConfirm()
{
    // 每轮只取一行，让空行对应实体确认键。
    std::string input;
    while (std::getline(std::cin, input))
    {
        if (input.empty())
            return true;

        // quit 对应实体退出键，让上层结束会话并释放资源。
        if (input == "quit")
            return false;

        // 其余输入只提醒重试，避免把坐标或其他文字当确认。
        std::cout << "回车确认，输入 quit 退出。\n" << std::flush;
    }
    // 终端关闭相当于操作员退出，不继续等待。
    return false;
}

// 让操作员在机械臂回观察位前确认场地，退出或终止输入返回 false。
bool Operator_prepare()
{
    // 提示立即刷新到终端，再等待人工确认能否开始回位。
    std::cout << "确认棋盘区域畅通，回车回观察位，quit 退出。\n" << std::flush;
    return readConfirm();
}

// 将视觉给出的 10×9 字符盘面交给操作员核对，确认返回 true，退出返回 false。
bool Operator_confirmOpening(const Board &board)
{
    // 从黑方底线开始，每行输出九个格子，与数字行列坐标一致。
    for (const auto &row : board)
    {
        std::string pieces(row.begin(), row.end());
        std::cout << pieces << '\n';
    }
    // 人工核对画面读到的棋子与实际摆法，再允许进入第一回合。
    std::cout << "核对开局盘面，回车确认，quit 退出。\n" << std::flush;
    return readConfirm();
}

// 通知玩家在实盘走棋，移开手后用回车交回控制。退出返回 false。
bool Operator_waitHuman()
{
    // 手离开画面后才触发后续核盘，避免遮挡棋子。
    std::cout << "请在实盘走子，移开手后回车确认，quit 退出。\n" << std::flush;
    return readConfirm();
}

//---------棋谱与提示显示区---------
// 从 game 取已确认棋谱和终局结果，输出到操作员终端。
void Operator_show(const ChessGame &game)
{
    // 显示的棋谱沿用程序内部的数字行列。
    std::cout << "棋谱";
    for (const Move &move : game.moves)
    {
        // 逐手显示起点和终点，行列与棋盘表及机械目标表一致。
        std::cout << " (" << move.fromRow << ',' << move.fromCol << ")→("
                  << move.toRow << ',' << move.toCol << ')';
    }
    // 一行棋谱结束后单独显示终局胜方。进行中的局面只显示棋谱。
    std::cout << '\n';

    if (game.result == RedWon)
        std::cout << "红胜\n";

    if (game.result == BlackWon)
        std::cout << "黑胜\n";
}

// 将失败原因交给错误输出，便于与正常棋谱分开查看。
void Operator_note(const char *message)
{
    std::cerr << message << '\n';
}
} // namespace scara
