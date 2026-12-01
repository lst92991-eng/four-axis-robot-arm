// 面向过程串起开局核盘、人机轮流走棋、落点确认和停车收尾，内部驱动各模块实体对象。
#include "game.hpp"
#include <exception>

namespace scara
{
//---------对局设备组---------
// 汇集一局游戏生命周期内的硬件与服务对象，离开作用域时由各自析构函数兜底释放。
struct GameDevices
{
    Drive drive;
    Camera camera;
    YoloDetector detector;
    ChessEngine engine;
    Operator console;
};

//---------开局区---------
// 按现场顺序初始化各模块对象并读取开局盘面。操作员确认返回 true，启动或核对失败返回 false。
static bool Game_open(const SiteConfig &site, const std::string &model,
                      GameDevices &dev, ArmMotion &motion, ChessGame &game)
{
    // 机械臂首次回位前，由人确认棋盘周围无人手和障碍。
    if (!dev.console.prepare())
        return false;

    // 取得驱动连接和有效机械参考，后续目标驱动角才有对应的实体姿态。
    if (!dev.drive.open())
    {
        dev.console.note("驱动未就绪");
        return false;
    }

    // 先确认电磁铁关断，回观察位时避免误吸棋子或金属件。
    if (!dev.drive.setMagnet(false))
    {
        dev.console.note("吸头关断未确认");
        return false;
    }

    // 吸头先回观察位，让相机看清完整开局。
    if (!motion.moveXY(site.observe))
    {
        dev.console.note("回观察位失败");
        return false;
    }

    // 按标定分辨率打开相机，开局和后续各回合共用这一实例。
    if (!dev.camera.open())
    {
        dev.console.note("相机打开失败");
        return false;
    }

    // 加载 RKNN 模型并绑定张量缓冲，整局共用。
    if (!dev.detector.open(model))
    {
        dev.console.note("棋子识别模型打开失败");
        return false;
    }

    // 按安装表配置棋力引擎目录、棋力等级与思考预算。
    dev.engine.configure(site.engineDir, site.skillLevel, site.thinkMs);

    // 以三张一致的识别盘面为开局候选，避免单帧误判进入棋谱。
    Board opening;
    if (!Vision_readBoard(dev.camera, dev.detector, site.board, site.crop, opening))
    {
        dev.console.note("无法读取开局盘面");
        return false;
    }

    // 检查棋子编码和一将一帅，建立初始盘面、行棋方和玩家执色。
    if (!game.reset(opening, site.redToMove, site.humanRed))
    {
        dev.console.note("开局盘面无法确认");
        return false;
    }
    // 显示识别结果，由操作员在开局前对照实物确认。
    return dev.console.confirmOpening(game.board());
}

//---------一手棋区---------
// 面向过程执行一手人棋或机棋，实盘确认后更新 game。正常完成或置位 quit 返回 true。
static bool Game_playTurn(const SiteConfig &site, GameDevices &dev,
                          ArmMotion &motion, ChessGame &game, bool &quit)
{
    // 本手合法表同时用于判负、识别人手走法和核对电脑应手。
    MoveList legal;
    if (!dev.engine.legalMoves(game, legal))
    {
        dev.console.note("棋力引擎无法返回合法走法");
        return false;
    }

    // 无合法着法时，象棋的困毙和将死都按当前行棋方负处理。
    if (legal.empty())
    {
        game.markNoLegalMoves();
        dev.console.show(game);
        return true;
    }

    // 人走和机走共用数字起终点及一次实盘核对结果，按当前行棋方选路径。
    Move move;
    Board seen;
    if (game.isHumanTurn())
    {
        // 玩家走完并移开手后确认。退出交给外层收尾，本手尚未记谱。
        if (!dev.console.waitHuman())
        {
            quit = true;
            return true;
        }

        // 重新取三张一致的盘面，确认手走后棋子已停在格点。
        if (!Vision_readBoard(dev.camera, dev.detector, site.board, site.crop, seen))
        {
            dev.console.note("无法读取手走后的盘面");
            return false;
        }

        // 对比旧盘和新盘，用唯一变空格与新落子格反推出合法走法。
        if (!ChessGame::inferMove(game.board(), seen, legal, move))
        {
            dev.console.note("手走后实盘未匹配唯一合法着法");
            return false;
        }
    }
    else
    {
        // 按配置的棋力和毫秒预算，向引擎请求一手电脑应手。
        if (!dev.engine.bestMove(game, move))
        {
            dev.console.note("棋力引擎无法返回最佳走法");
            return false;
        }

        // 应手须在本手合法表中唯一匹配，才允许转成实际动作。
        if (!ChessGame::isListed(legal, move))
        {
            dev.console.note("电脑应手不在合法表中");
            return false;
        }

        // 搬棋前重新读取棋盘，防止等引擎时有人碰动棋子。
        if (!Vision_readBoard(dev.camera, dev.detector, site.board, site.crop, seen))
        {
            dev.console.note("无法读取搬棋前盘面");
            return false;
        }

        // 实盘任一格与已确认盘面不同，本手停止在搬棋前。
        if (seen != game.board())
        {
            dev.console.note("搬棋前实盘与棋谱不一致");
            return false;
        }

        // 保留已确认的盘面，用副本查看目标格是否已有被吃棋并预演落子结果。
        Board expected = game.board();
        bool capture = expected[move.toRow][move.toCol] != '.';
        ChessGame::movePiece(expected, move);

        // 用数字起终点查出预先标定的 J2、J3 驱动角，执行弃子、取放与回观察位。
        JointTarget source = site.cells[move.fromRow][move.fromCol];
        JointTarget target = site.cells[move.toRow][move.toCol];
        if (!motion.playTurn(source, target, site.discard, site.observe, capture))
        {
            dev.console.note("机械臂取放失败");
            return false;
        }

        // 只有机械臂回到观察位后，才拍照读取落子后的实盘。
        if (!Vision_readBoard(dev.camera, dev.detector, site.board, site.crop, seen))
        {
            dev.console.note("无法读取落子后盘面");
            return false;
        }

        // 对照预演的整张盘面，同时检查起点清空、目标落子和其他格。
        if (seen != expected)
        {
            dev.console.note("落点核对不符");
            return false;
        }
    }

    // 只有实盘确认成功，才记谱和换边。
    game.commit(move);
    dev.console.show(game);
    return true;
}

//---------停车收尾区---------
// 收尾时分别请求停稳和关磁，并显式释放视觉资源。两项设备反馈均确认才返回 true。
static bool Game_close(GameDevices &dev)
{
    // 先请求各轴停车，并独立请求关磁，任一失败时仍尝试另一项。
    bool stopped = dev.drive.stop();
    bool magnetOff = dev.drive.setMagnet(false);
    // 运动收尾请求已经发出，关闭采集并释放 NPU 内存。
    dev.camera.close();
    dev.detector.close();

    // 停车和磁铁关断均需反馈，缺一项都应报告现场状态。
    if (!stopped || !magnetOff)
    {
        dev.console.note("停车或磁铁关断未确认");
        return false;
    }
    return true;
}

//---------对局主循环区---------
// 从安装表与模型路径启动整局，返回进程退出码。正常结束返回 0，安装、开局、回合或收尾失败返回 1。
int Game_run(const std::string &installation, const std::string &model)
{
    GameDevices dev;

    // 启动设备前加载安装表，先生成整盘坐标、动作高度和引擎参数。
    SiteConfig site;
    if (!site.load(installation))
    {
        dev.console.note("安装表无效，请核对标定、行程与弃子位参数");
        return 1;
    }

    ArmMotion motion(dev.drive, site.arm, site.heights, site.speed);
    ChessGame game;
    bool quit = false;
    bool ok = false;
    try
    {
        ok = Game_open(site, model, dev, motion, game);
        // 本手成功、无人退出且未判终局时，继续处理下一手。
        while (ok && !quit && game.result() == Playing)
        {
            ok = Game_playTurn(site, dev, motion, game, quit);
        }
    }
    catch (const std::exception &error)
    {
        // 设备库出错时也进入相同的停车和资源释放流程。
        dev.console.note(error.what());
        ok = false;
    }

    // 进入开局流程后，成功、正常退出和失败都汇入同一个停机收尾。
    bool closed = Game_close(dev);
    if (!ok || !closed)
        return 1;

    return 0;
}
} // namespace scara
