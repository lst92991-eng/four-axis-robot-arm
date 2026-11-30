// 业务顺序为开局核盘、走一手、核对落点和记谱。
#include "game.hpp"
#include "chess/engine.hpp"
#include "vision/capture.hpp"

namespace scara
{
//---------开局区---------
static bool fail(const char *reason) { Operator_note(reason); return false; }

static bool readBoard(const SiteConfig &site, const std::string &model, Board &seen)
{
    // 读取稳定盘面后释放相机和模型内存。
    Camera_open();
    bool ok = Yolo_open(model) && Vision_readBoard(site.board, site.crop, seen, site.discardSide);
    Camera_close();
    Yolo_close();
    return ok;
}

static bool Game_open(const SiteConfig &site, const std::string &model, ChessGame &game)
{
    if (!Operator_prepare()) return false;
    if (!Drive_open()) return fail("驱动未就绪");
    if (!Drive_magnet(false)) return fail("吸头关断未确认");
    if (!Motion_moveXY(site.arm, site.heights, site.speed, site.observe)) return fail("回观察位失败");

    Board opening;
    if (!readBoard(site, model, opening)) return fail("无法读取开局盘面");
    if (!Chess_reset(game, opening, site.redToMove, site.humanRed)) return fail("开局盘面无法确认");
    return Operator_confirmOpening(game.board);
}

//---------一手棋区---------
static bool Game_playTurn(const SiteConfig &site, const std::string &model, ChessGame &game, bool &quit)
{
    MoveList legal;
    if (!Engine_open(site.engineDir, site.skillLevel) || !Engine_legalMoves(game, legal))
        return fail("棋力引擎无法返回合法走法");

    // 无合法走法时，由当前行棋方判负。
    if (legal.empty())
    {
        game.result = game.redToMove ? BlackWon : RedWon;
        Operator_show(game);
        return true;
    }

    Move move;
    Command command = Select;
    if (game.redToMove == game.humanRed) command = Operator_read(game, legal, move);
    else if (!Engine_bestMove(game, site.thinkMs, move)) return fail("棋力引擎无法返回最佳走法");

    // RV1106 释放引擎内存后再打开相机与模型。
    Engine_close();
    quit = command == Quit;
    if (quit) return true;
    if (command == Resign || command == AgreeDraw)
    {
        if (command == AgreeDraw) game.result = Draw;
        else if (game.humanRed) game.result = BlackWon;
        else game.result = RedWon;
        Operator_show(game);
        return true;
    }

    Board seen;
    if (command == HandMoved)
    {
        if (!readBoard(site, model, seen) || !Chess_inferMove(game.board, seen, legal, move))
            return fail("手走后实盘未匹配唯一合法着法");
    }
    else
    {
        // 搬棋前先核对当前盘面，随后算出应当看到的落点盘面。
        if (!Chess_isListed(legal, move)) return fail("所选走法不在合法表中");
        if (!readBoard(site, model, seen) || seen != game.board) return fail("搬棋前实盘与棋谱不一致");
        Board expected = game.board;
        bool capture = expected[move.toRow][move.toCol] != '.';
        Chess_movePiece(expected, move);
        if (!Motion_playTurn(site.arm, site.heights, site.speed, site.cells[move.fromRow][move.fromCol],
                             site.cells[move.toRow][move.toCol], site.discard, site.observe, capture))
            return fail("机械臂取放失败");
        if (!readBoard(site, model, seen)) return fail("无法读取落子后盘面");
        if (seen != expected) return fail("落点核对不符");
    }

    Chess_commit(game, move);
    Operator_show(game);
    return true;
}

//---------对局循环区---------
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
    bool quit = false;
    while (ok && !quit && game.result == Playing)
        ok = Game_playTurn(site, model, game, quit);

    bool closed = Game_close();
    return ok && closed ? 0 : 1;
}

//---------停车收尾区---------
bool Game_close()
{
    // 停车和关磁分别确认，通信故障时也尝试关磁。
    bool stopped = Drive_stop();
    bool off = Drive_magnet(false);
    Engine_close();
    Camera_close();
    Yolo_close();
    if (stopped && off) return true;
    return fail("停车或磁铁关断未确认");
}
} // namespace scara
