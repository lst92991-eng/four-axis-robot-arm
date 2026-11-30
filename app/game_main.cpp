// RV1106 对局程序入口。
#include "game.hpp"

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        scara::Operator_note("用法  scara_game 安装表 RKNN模型");
        return 2;
    }
    return scara::Game_run(argv[1], argv[2]);
}
