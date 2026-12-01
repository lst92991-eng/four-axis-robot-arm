// RV1106 对局程序入口，面向过程接收参数并进入对局主循环。
#include "game.hpp"

//---------板端程序入口区---------
// 接收安装表和模型路径。参数不符合用法返回 2，否则交付对局退出码。
int main(int argc, char **argv)
{
    // 两个路径都是开局前的外部输入，参数不匹配时显示用法。
    if (argc != 3)
    {
        scara::Operator console;
        console.note("用法  scara_game 安装表 RKNN模型");
        return 2;
    }

    // 从命令行取得本机安装表和棋子识别模型。
    std::string installation = argv[1];
    std::string model = argv[2];
    // 交由共用对局入口统一管理开局、逐手执行和停车。
    return scara::Game_run(installation, model);
}
