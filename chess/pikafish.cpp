// 按 UCI 顺序握手、读合法表和最佳走法。
#include "engine.hpp"
#include "os/uci_pipe.hpp"
namespace scara
{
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
    if (!opened || !UciPipe_write("uci\n") || !waitFor("uciok")) return false;
    std::string options = "setoption name Threads value 1\nsetoption name Hash value 4\n";
    options += "setoption name Skill Level value " + std::to_string(skillLevel) + "\nisready\n";
    return UciPipe_write(options) && waitFor("readyok");
}
static std::string position(const ChessGame &game)
{
    std::string line = "position fen " + game.baseFen;
    if (!game.history.empty()) line += " moves " + game.history;
    return line + '\n';
}
bool Engine_legalMoves(const ChessGame &game, MoveList &legal)
{
    legal.clear();
    if (!UciPipe_write(position(game) + "go perft 1\n")) return false;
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
void Engine_close()
{
    if (opened) UciPipe_close();
    opened = false;
}
}
