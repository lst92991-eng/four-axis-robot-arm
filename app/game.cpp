#include "game.hpp"
#include "vision/capture.hpp"
#include <exception>

namespace scara
{
//---------开局区---------
// 用 site 的现场配置和 model 的 RKNN 模型核对实盘，将开局写入 game。
static bool Game_open(const SiteConfig &site, const std::string &model, ChessGame &game)
{
    // 先确认机械臂的工作区域畅通，再进入观察位。
    if (!Operator_prepare())
        return false;

    if (!Drive_open())
    {
        Operator_note("驱动未就绪");
        return false;
    }

    if (!Drive_magnet(false))
    {
        Operator_note("吸头关断未确认");
        return false;
    }

    if (!Motion_moveXY(site.arm, site.heights, site.speed, site.observe))
    {
        Operator_note("回观察位失败");
        return false;
    }

    // 整局共用同一个相机和模型。
    if (!Camera_open())
    {
        Operator_note("相机打开失败");
        return false;
    }

    if (!Yolo_open(model))
    {
        Operator_note("棋子识别模型打开失败");
        return false;
    }

    Board opening;
    if (!Vision_readBoard(site.board, site.crop, opening))
    {
        Operator_note("无法读取开局盘面");
        return false;
    }

    if (!Chess_reset(game, opening, site.redToMove, site.humanRed))
    {
        Operator_note("开局盘面无法确认");
        return false;
    }
    return Operator_confirmOpening(game.board);
}

//---------一手棋区---------
static bool Game_playTurn(const SiteConfig &site, ChessGame &game, bool &quit)
{
    // 本手合法表同时用于判负、识别人手走法和核对电脑应手。
    MoveList legal;
    if (!Engine_legalMoves(site.engineDir, game, legal))
    {
        Operator_note("棋力引擎无法返回合法走法");
        return false;
    }

    if (legal.empty())
    {
        if (game.redToMove)
            game.result = BlackWon;
        else
            game.result = RedWon;

        Operator_show(game);
        return true;
    }

    Move move;
    Board seen;
    bool humanTurn = game.redToMove == game.humanRed;
    if (humanTurn)
    {
        // 玩家移开手再确认，用新盘面反查唯一合法走法。
        if (!Operator_waitHuman())
        {
            quit = true;
            return true;
        }

        if (!Vision_readBoard(site.board, site.crop, seen))
        {
            Operator_note("无法读取手走后的盘面");
            return false;
        }

        if (!Chess_inferMove(game.board, seen, legal, move))
        {
            Operator_note("手走后实盘未匹配唯一合法着法");
            return false;
        }
    }
    else
    {
        // 电脑给出起终点，再核对该走法确实出现在本手合法表内。
        if (!Engine_bestMove(site.engineDir, game, site.skillLevel, site.thinkMs, move))
        {
            Operator_note("棋力引擎无法返回最佳走法");
            return false;
        }

        if (!Chess_isListed(legal, move))
        {
            Operator_note("电脑应手不在合法表中");
            return false;
        }

        // 搬棋前核对实盘。如果起点的棋子已被碰动，停止本手。
        if (!Vision_readBoard(site.board, site.crop, seen))
        {
            Operator_note("无法读取搬棋前盘面");
            return false;
        }

        if (seen != game.board)
        {
            Operator_note("搬棋前实盘与棋谱不一致");
            return false;
        }

        // 在棋盘副本上试走，目标格原有棋子时先把它送到盘外。
        Board expected = game.board;
        char targetPiece = expected[move.toRow][move.toCol];
        bool capture = targetPiece != '.';
        Chess_movePiece(expected, move);

        // 按起终点查已算好的驱动角，完成搬运后回观察位。
        JointTarget source = site.cells[move.fromRow][move.fromCol];
        JointTarget target = site.cells[move.toRow][move.toCol];
        bool moved = Motion_playTurn(site.arm, site.heights, site.speed, source, target,
                                     site.discard, site.observe, capture);
        if (!moved)
        {
            Operator_note("机械臂取放失败");
            return false;
        }

        if (!Vision_readBoard(site.board, site.crop, seen))
        {
            Operator_note("无法读取落子后盘面");
            return false;
        }

        if (seen != expected)
        {
            Operator_note("落点核对不符");
            return false;
        }
    }

    // 只有实盘确认成功，才记谱和换边。
    Chess_commit(game, move);
    Operator_show(game);
    return true;
}

//---------停车收尾区---------
bool Game_close()
{
    // 停车和关磁分别确认，通信故障时也尝试关磁。
    bool stopped = Drive_stop();
    bool magnetOff = Drive_magnet(false);
    Camera_close();
    Yolo_close();

    if (!stopped || !magnetOff)
    {
        Operator_note("停车或磁铁关断未确认");
        return false;
    }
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
    bool quit = false;
    bool ok = false;
    try
    {
        ok = Game_open(site, model, game);
        while (ok && !quit && game.result == Playing)
        {
            ok = Game_playTurn(site, game, quit);
        }
    }
    catch (const std::exception &error)
    {
        // 设备库出错时也进入相同的停车和资源释放流程。
        Operator_note(error.what());
        ok = false;
    }

    bool closed = Game_close();
    if (!ok || !closed)
        return 1;

    return 0;
}
} // namespace scara
