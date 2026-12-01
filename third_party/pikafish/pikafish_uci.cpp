// 引擎配套层，负责把数字棋局转换为 Pikafish 的请求格式。
#include "chess/chess.hpp"
#include "uci_pipe.hpp"
#include <string_view>
#include <utility>

namespace scara
{
namespace
{
bool parseUci(std::string_view text, Move &move)
{
    if (text.size() != 4)
        return false;

    Move parsed;
    parsed.fromRow = Rows - 1 - (text[1] - '0');
    parsed.fromCol = text[0] - 'a';
    parsed.toRow = Rows - 1 - (text[3] - '0');
    parsed.toCol = text[2] - 'a';
    if (parsed.fromRow < 0 || parsed.fromRow >= Rows || parsed.toRow < 0 || parsed.toRow >= Rows ||
        parsed.fromCol < 0 || parsed.fromCol >= Columns || parsed.toCol < 0 || parsed.toCol >= Columns ||
        (parsed.fromRow == parsed.toRow && parsed.fromCol == parsed.toCol))
        return false;

    move = parsed;
    return true;
}

std::string toUci(const Move &move)
{
    std::string text;
    text += char('a' + move.fromCol);
    text += char('0' + Rows - 1 - move.fromRow);
    text += char('a' + move.toCol);
    text += char('0' + Rows - 1 - move.toRow);
    return text;
}

std::string toFen(const Board &board, bool redToMove)
{
    std::string text;
    for (const auto &rank : board)
    {
        if (!text.empty())
            text += '/';
        int empty = 0;
        for (char piece : rank)
        {
            if (piece == '.')
            {
                ++empty;
                continue;
            }
            if (empty != 0)
                text += char('0' + empty);
            text += piece;
            empty = 0;
        }
        if (empty != 0)
            text += char('0' + empty);
    }
    text += redToMove ? " w - - 0 1" : " b - - 0 1";
    return text;
}

std::string position(const ChessGame &game)
{
    // 走奇数手后轮到另一方，从当前行棋方和棋谱长度可还原开局方。
    bool startRed = game.redToMove();
    if (game.moves().size() % 2 != 0)
        startRed = !startRed;

    std::string line = "position fen " + toFen(game.startBoard(), startRed);
    if (!game.moves().empty())
    {
        line += " moves";
        for (const Move &move : game.moves())
        {
            line += ' ';
            line += toUci(move);
        }
    }
    line += '\n';
    return line;
}

bool waitFor(const char *reply)
{
    std::string line;
    while (UciPipe_readLine(line))
    {
        if (line == reply)
            return true;
    }
    return false;
}

bool greetEngine(int skillLevel)
{
    if (!UciPipe_write("uci\n") || !waitFor("uciok"))
        return false;

    // 板端使用一个线程和 4 MiB 哈希表。
    std::string options = "setoption name Threads value 1\nsetoption name Hash value 4\n";
    options += "setoption name Skill Level value " + std::to_string(skillLevel) + "\nisready\n";
    return UciPipe_write(options) && waitFor("readyok");
}

struct ClosePipe
{
    ~ClosePipe()
    {
        UciPipe_close();
    }
};

bool readLegalMoves(MoveList &moves)
{
    // 每条合法走法形如 a3a4: 1，最后一行给出总条数。
    std::string line;
    while (UciPipe_readLine(line))
    {
        if (line.empty())
            continue;
        if (line.front() == 'N')
            return line == "Nodes searched: " + std::to_string(moves.size());

        Move move;
        if (line.size() != 7 || line.substr(4) != ": 1" || !parseUci(line.substr(0, 4), move))
            return false;

        moves.push_back(move);
    }
    return false;
}
} // namespace

void ChessEngine::configure(std::string engineDir, int skillLevel, int thinkMs)
{
    engineDir_ = std::move(engineDir);
    skillLevel_ = skillLevel;
    thinkMs_ = thinkMs;
}

bool ChessEngine::legalMoves(const ChessGame &game, MoveList &legal) const
{
    legal.clear();
    if (!UciPipe_open(engineDir_))
        return false;
    ClosePipe pipe;

    constexpr int FullSkill = 20;
    if (!greetEngine(FullSkill))
        return false;
    if (!UciPipe_write(position(game) + "go perft 1\n"))
        return false;

    MoveList moves;
    if (!readLegalMoves(moves))
        return false;

    legal = std::move(moves);
    return true;
}

bool ChessEngine::bestMove(const ChessGame &game, Move &best) const
{
    best = {};
    if (!UciPipe_open(engineDir_))
        return false;
    ClosePipe pipe;

    if (!greetEngine(skillLevel_))
        return false;
    std::string command = position(game) + "go movetime " + std::to_string(thinkMs_) + "\n";
    if (!UciPipe_write(command, thinkMs_ + 2000))
        return false;

    std::string line;
    while (UciPipe_readLine(line))
    {
        if (line.compare(0, 9, "bestmove ") == 0)
            return parseUci(line.substr(9, 4), best);
    }
    return false;
}
} // namespace scara
