// 串起开局核盘、人机轮流走棋、落点确认和停车收尾。
#include "game.hpp"
#include "vision/capture.hpp"
#include <exception>

namespace scara
{
//---------开局区---------
// 用现场配置和 RKNN 模型读取开局，将盘面及执色写入 game。操作员确认返回 true，启动或核对失败返回 false。
static bool Game_open(const SiteConfig &site, const std::string &model, ChessGame &game)
{
    // 机械臂首次回位前，由人确认棋盘周围无人手和障碍。
    if (!Operator_prepare())
        return false;

    // 取得驱动连接和有效机械参考，后续目标驱动角才有对应的实体姿态。
    if (!Drive_open())
    {
        Operator_note("驱动未就绪");
        return false;
    }

    // 先确认电磁铁关断，回观察位时避免误吸棋子或金属件。
    if (!Drive_magnet(false))
    {
        Operator_note("吸头关断未确认");
        return false;
    }

    // 吸头先回观察位，让相机看清完整开局。
    if (!Motion_moveXY(site.arm, site.heights, site.speed, site.observe))
    {
        Operator_note("回观察位失败");
        return false;
    }

    // 按标定分辨率打开相机，开局和后续各回合共用这一路画面。
    if (!Camera_open())
    {
        Operator_note("相机打开失败");
        return false;
    }

    // 模型与 NPU 缓冲整局共用，直到收尾才统一释放。
    if (!Yolo_open(model))
    {
        Operator_note("棋子识别模型打开失败");
        return false;
    }

    // 以三张一致的识别盘面为开局候选，避免单帧误判进入棋谱。
    Board opening;
    if (!Vision_readBoard(site.board, site.crop, opening))
    {
        Operator_note("无法读取开局盘面");
        return false;
    }

    // 检查棋子编码和一将一帅，再建立初始盘面、行棋方和玩家执色。
    if (!Chess_reset(game, opening, site.redToMove, site.humanRed))
    {
        Operator_note("开局盘面无法确认");
        return false;
    }
    // 显示识别结果，由操作员在开局前对照实物确认。
    return Operator_confirmOpening(game.board);
}

//---------一手棋区---------
// 用 site 核对或搬运一手棋，实盘确认后更新 game。正常结束本手或置位 quit 返回 true，处理失败返回 false。
static bool Game_playTurn(const SiteConfig &site, ChessGame &game, bool &quit)
{
    // 本手合法表同时用于判负、识别人手走法和核对电脑应手。
    MoveList legal;
    if (!Engine_legalMoves(site.engineDir, game, legal))
    {
        Operator_note("棋力引擎无法返回合法走法");
        return false;
    }

    // 无合法着法时，象棋的困毙和将死都按当前行棋方负处理。
    if (legal.empty())
    {
        if (game.redToMove)
            game.result = BlackWon;
        else
            game.result = RedWon;

        // 已判终局，显示胜负，外层循环据此结束。
        Operator_show(game);
        return true;
    }

    // 人走和机走共用数字起终点及一次实盘核对结果，按玩家执色选路径。
    Move move;
    Board seen;
    bool humanTurn = game.redToMove == game.humanRed;
    if (humanTurn)
    {
        // 玩家走完并移开手后确认。退出交给外层收尾，本手尚未记谱。
        if (!Operator_waitHuman())
        {
            quit = true;
            return true;
        }

        // 重新取三张一致的盘面，确认手走后棋子已停在格点。
        if (!Vision_readBoard(site.board, site.crop, seen))
        {
            Operator_note("无法读取手走后的盘面");
            return false;
        }

        // 对比旧盘和新盘，用唯一变空格与新落子格反推出合法走法。
        if (!Chess_inferMove(game.board, seen, legal, move))
        {
            Operator_note("手走后实盘未匹配唯一合法着法");
            return false;
        }
    }
    else
    {
        // 按设置的棋力和毫秒预算，向引擎请求一手电脑应手。
        if (!Engine_bestMove(site.engineDir, game, site.skillLevel, site.thinkMs, move))
        {
            Operator_note("棋力引擎无法返回最佳走法");
            return false;
        }

        // 应手须在本手合法表中唯一匹配，才允许转成实际动作。
        if (!Chess_isListed(legal, move))
        {
            Operator_note("电脑应手不在合法表中");
            return false;
        }

        // 搬棋前重新读取棋盘，防止等引擎时有人碰动棋子。
        if (!Vision_readBoard(site.board, site.crop, seen))
        {
            Operator_note("无法读取搬棋前盘面");
            return false;
        }

        // 实盘任一格与已确认盘面不同，本手停止在搬棋前。
        if (seen != game.board)
        {
            Operator_note("搬棋前实盘与棋谱不一致");
            return false;
        }

        // 保留已确认的盘面，用副本查看目标格是否已有被吃棋。
        Board expected = game.board;
        char targetPiece = expected[move.toRow][move.toCol];
        bool capture = targetPiece != '.';
        // 在副本预演走法，生成动作结束后应看到的整盘结果。
        Chess_movePiece(expected, move);

        // 用同一对数字起终点直接查出预先标定的 J2、J3 驱动角。
        JointTarget source = site.cells[move.fromRow][move.fromCol];
        JointTarget target = site.cells[move.toRow][move.toCol];
        // 按需要先弃子，再完成取放与回观察位，为最后核盘让出视野。
        bool moved = Motion_playTurn(site.arm, site.heights, site.speed, source, target,
                                     site.discard, site.observe, capture);
        if (!moved)
        {
            Operator_note("机械臂取放失败");
            return false;
        }

        // 只有机械臂回到观察位后，才拍照读取落子后的实盘。
        if (!Vision_readBoard(site.board, site.crop, seen))
        {
            Operator_note("无法读取落子后盘面");
            return false;
        }

        // 对照预演的整张盘面，同时检查起点清空、目标落子和其他格。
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
// 收尾时分别请求停稳和关磁，并释放视觉资源。两项设备反馈均确认才返回 true。
bool Game_close()
{
    // 先请求各轴停车，并独立请求关磁，任一失败时仍尝试另一项。
    bool stopped = Drive_stop();
    bool magnetOff = Drive_magnet(false);
    // 运动收尾请求已经发出，关闭采集并释放 NPU 内存。
    Camera_close();
    Yolo_close();

    // 停车和磁铁关断均需反馈，缺一项都应报告现场状态。
    if (!stopped || !magnetOff)
    {
        Operator_note("停车或磁铁关断未确认");
        return false;
    }
    return true;
}

//---------对局循环区---------
// 从安装表与模型路径启动整局，返回进程退出码。正常结束返回 0，安装、开局、回合或收尾失败返回 1。
int Game_run(const std::string &installation, const std::string &model)
{
    // 启动设备前加载安装表，先生成整盘坐标、动作高度和引擎参数。
    SiteConfig site;
    if (!Site_load(installation, site))
    {
        Operator_note("安装表无效，请核对标定、行程与弃子位参数");
        return 1;
    }

    // 开局成功才进入回合，quit 用于传出操作员的正常退出。
    ChessGame game;
    bool quit = false;
    bool ok = false;
    try
    {
        ok = Game_open(site, model, game);
        // 本手成功、无人退出且未判终局时，继续处理下一手。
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

    // 进入开局流程后，成功、正常退出和失败都汇入同一个停机收尾。
    bool closed = Game_close();
    // 回合失败或设备收尾未确认都要给调用方一个失败退出码。
    if (!ok || !closed)
        return 1;

    return 0;
}
} // namespace scara
