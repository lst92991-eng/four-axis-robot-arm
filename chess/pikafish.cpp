// 按 UCI 顺序握手、读合法表和最佳走法。
#include "engine.hpp"
#include "engine/uci_pipe.hpp"

namespace scara
{
//---------会话握手区---------
static bool opened = false;

static bool waitFor(const char *reply)
{
    std::string line;
    while (UciPipe_readLine(line))
        if (line == reply) return true;
    return false;
}

bool Engine_open(const std::string &directory, int skillLevel)
{
    opened = UciPipe_open(directory);
    if (!opened) return false;

    // 板端只用一个搜索线程，哈希表限制为 4 MB。
    std::string options = "setoption name Threads value 1\nsetoption name Hash value 4\n";
    options += "setoption name Skill Level value " + std::to_string(skillLevel) + "\nisready\n";
    bool greeted = UciPipe_write("uci\n") && waitFor("uciok");
    opened = greeted && UciPipe_write(options) && waitFor("readyok");
    // 握手失败立即收掉本次子进程。
    if (!opened) UciPipe_close();
    return opened;
}

//---------合法走法与搜索区---------
static std::string position(const ChessGame &game)
{
    // 引擎从初始局面重放已确认的棋谱。
    std::string line = "position fen " + game.baseFen;
    if (!game.history.empty()) line += " moves " + game.history;
    return line + '\n';
}

bool Engine_legalMoves(const ChessGame &game, MoveList &legal)
{
    legal.clear();
    if (!UciPipe_write(position(game) + "go perft 1\n")) return false;

    // 每条合法走法形如 a3a4: 1，最后一行给出总条数。
    std::string line;
    while (UciPipe_readLine(line))
    {
        if (line.empty()) continue;
        if (line.front() == 'N') return line == "Nodes searched: " + std::to_string(legal.size());
        Move move;
        if (line.size() != 7 || line.substr(4) != ": 1" || !Chess_parseUci(line.substr(0, 4), move))
            return false;
        legal.push_back(move);
    }
    return false;
}

bool Engine_bestMove(const ChessGame &game, int thinkMs, Move &best)
{
    if (!UciPipe_write(position(game) + "go movetime " + std::to_string(thinkMs) + "\n", thinkMs + 2000))
        return false;

    std::string line;
    while (UciPipe_readLine(line))
        if (line.compare(0, 9, "bestmove ") == 0) return Chess_parseUci(line.substr(9, 4), best);
    return false;
}

//---------关闭引擎区---------
void Engine_close()
{
    if (opened) UciPipe_close();
    opened = false;
}
} // namespace scara
