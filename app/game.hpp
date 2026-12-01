// 封装操作员交互类，并声明面向过程的对局主流程入口。
#pragma once
#include "site.hpp"

namespace scara
{
//---------操作与显示类---------
class Operator
{
public:
    // 提醒操作员确认棋盘周围畅通，回车确认返回 true，退出或输入结束返回 false。
    bool prepare();
    // 显示 10×9 开局盘面供实物对照，操作员确认返回 true，退出返回 false。
    bool confirmOpening(const Board &board);
    // 等待玩家走完并移开手，回车确认返回 true，输入 quit 或遇到 EOF 返回 false。
    bool waitHuman();
    // 将已确认的数字行列棋谱及胜负显示给操作员。
    void show(const ChessGame &game);
    // 将诊断文字写到错误输出，供操作员定位当前失败步骤。
    void note(const char *message);
};

//---------面向过程对局主流程入口---------
// 接收安装表和 RKNN 模型路径，串起开局核盘、逐手对局与统一停机收尾。
int Game_run(const std::string &installation, const std::string &model);
} // namespace scara
