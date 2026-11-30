// RV1106 对局程序入口。
#include "game.hpp"

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        scara::Operator_note("用法  scara_game 安装表 RKNN模型");
        return 2;
    }

    // 从命令行取得本机安装表和棋子识别模型。
    std::string installation = argv[1];
    std::string model = argv[2];
    return scara::Game_run(installation, model);
}
