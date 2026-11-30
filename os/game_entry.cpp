// 设备库异常在平台入口完成同一套停车收尾。
#include "app/game.hpp"
#include "os/operator.hpp"
#include <exception>

namespace scara
{
int Runtime_run(const std::string &installation, const std::string &model)
{
    try { return Game_run(installation, model); }
    catch (const std::exception &error) { Operator_note(error.what()); }
    Game_close();
    return 1;
}
}
