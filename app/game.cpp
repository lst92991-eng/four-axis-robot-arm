// 核盘、走棋、记谱。任一现场失败进入统一收尾。
#include "game.hpp"
#include "chess/engine.hpp"
#include "os/drive.hpp"
#include "os/operator.hpp"
#include "vision/capture.hpp"
namespace scara
{
static bool fail(const char *reason) { Operator_note(reason); return false; }
static bool readBoard(const SiteConfig &site, const std::string &model, Board &seen)
{
    Camera_open();
    bool ok = Yolo_open(model) && Vision_readBoard(site.board, site.crop, seen, site.discardSide);
    Camera_close();
    Yolo_close();
    return ok;
}
//---------开局区---------
bool Game_open(const SiteConfig &site, const std::string &model, ChessGame &game)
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
bool Game_playTurn(const SiteConfig &site, const std::string &model, ChessGame &game)
{
    MoveList legal;
    if (!Engine_open(site.engineDir, site.skillLevel) || !Engine_legalMoves(game, legal))
        return fail("棋力引擎无法返回合法走法");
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
    if (command == Quit) return true;
    if (command == Resign || command == AgreeDraw)
    {
        game.result = command == AgreeDraw ? Draw : game.humanRed ? BlackWon : RedWon;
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
}
