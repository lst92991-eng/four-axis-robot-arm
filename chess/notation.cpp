// 走法文本和起始局面采用皮卡鱼的 UCI、FEN 格式。
#include "chess.hpp"

namespace scara
{
//---------UCI 走法转换区---------
// 四个行列索引须落在棋盘上，起终点也要不同。
static bool onBoard(const Move &m)
{
    return m.fromRow >= 0 && m.fromRow < Rows && m.toRow >= 0 && m.toRow < Rows &&
           m.fromCol >= 0 && m.fromCol < Columns && m.toCol >= 0 && m.toCol < Columns &&
           (m.fromRow != m.toRow || m.fromCol != m.toCol);
}

bool Chess_parseUci(std::string_view text, Move &move)
{
    move = {};
    if (text.size() != 4) return false;
    // UCI 行号从红方底线起算，棋盘数组从黑方底线起算。
    Move parsed{Rows - 1 - (text[1] - '0'), text[0] - 'a',
                Rows - 1 - (text[3] - '0'), text[2] - 'a'};
    if (!onBoard(parsed)) return false;
    move = parsed;
    return true;
}

// 输入起点终点行列，展开成引擎棋谱的两对列、行字符。
std::string Chess_toUci(const Move &move)
{
    std::string text;
    text += char('a' + move.fromCol);
    text += char('0' + Rows - 1 - move.fromRow);
    text += char('a' + move.toCol);
    text += char('0' + Rows - 1 - move.toRow);
    return text;
}

//---------开局局面编码区---------
// 开局 FEN 只记录起始盘面和行棋方，随后由 UCI moves 交付棋谱。
std::string Chess_toFen(const Board &board, bool redToMove)
{
    std::string result;
    for (const auto &rank : board)
    {
        if (!result.empty()) result += '/';
        int empty = 0;
        for (char piece : rank)
        {
            if (piece == '.')
            {
                ++empty;
                continue;
            }

            // 先写棋子前面的空格数，再写棋子。
            if (empty) result += char('0' + empty);
            result += piece;
            empty = 0;
        }
        // 写出这一行末尾连续的空格数。
        if (empty) result += char('0' + empty);
    }
    result += redToMove ? " w - - 0 1" : " b - - 0 1";
    return result;
}
} // namespace scara
