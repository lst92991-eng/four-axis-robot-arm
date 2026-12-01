// 约定对局入口、停车收尾和操作员输入输出接口。
#pragma once
#include "site.hpp"

namespace scara
{
//---------操作与显示接口区---------
// 提醒操作员确认棋盘周围畅通。回车确认返回 true，退出或输入结束返回 false。
bool Operator_prepare();
// 显示 10×9 开局盘面供实物对照。操作员确认返回 true，退出或输入结束返回 false。
bool Operator_confirmOpening(const Board &board);
// 等待玩家走完并移开手。回车确认返回 true，输入 quit 或遇到 EOF 返回 false。
bool Operator_waitHuman();
// 将 game 中已确认的数字行列棋谱及胜负显示给操作员。
void Operator_show(const ChessGame &game);
// 将 message 指向的诊断文字写到错误输出，供操作员定位当前失败步骤。
void Operator_note(const char *message);

//---------对局接口区---------
// 接收安装表和 RKNN 模型路径。正常完成或回合中退出且收尾成功返回 0，其余失败返回 1。
int Game_run(const std::string &installation, const std::string &model);
// 请求停车和关磁，并释放相机与模型。两项驱动反馈均确认返回 true，任一未确认返回 false。
bool Game_close();
} // namespace scara
