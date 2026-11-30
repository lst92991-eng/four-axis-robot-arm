#include "game.hpp"
#include "os/operator.hpp"
#include "os/drive.hpp"
#include "chess/engine.hpp"
#include "vision/capture.hpp"
namespace scara
{
//---------主循环区---------
int Game_run(const std::string &installation, const std::string &model)
{
    SiteConfig site;
    if (!Site_load(installation, site))
    {
        Operator_note("安装表无效，请核对标定、行程与弃子位参数");
        return 1;
    }
    ChessGame game;
    bool ok = Game_open(site, model, game);
    while (ok && Operator_running() && game.result == Playing) ok = Game_playTurn(site, model, game);
    bool closed = Game_close();
    return ok && closed ? 0 : 1;
}

//---------收尾区---------
bool Game_close()
{
    // 停车和关磁分别确认，通信故障时也尝试关磁。
    bool stopped = Drive_stop();
    bool off = Drive_magnet(false);
    Engine_close();
    Camera_close();
    Yolo_close();
    if (!stopped || !off) Operator_note("停车或磁铁关断未确认");
    return stopped && off;
}
}
