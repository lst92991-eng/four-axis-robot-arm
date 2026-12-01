// 从实盘建立棋局，校验人手差分并在确认后更新数字棋谱。
#include "chess.hpp"
#include <string_view>

namespace scara
{
//---------开局区---------
// 返回标准开局的 10×9 字符棋盘，行号从黑方底线起算。
Board ChessGame::initialBoard()
{
    // 标准开局按行保存，小写为黑方，大写为红方，'.' 为空位。
    const char rows[Rows][Columns + 1] = {
        // 第 0～3 行是黑方底线和炮卒所在区域。
        "rnbakabnr",
        ".........",
        ".c.....c.",
        "p.p.p.p.p",
        ".........",
        ".........",
        // 第 6～9 行按红方兵、炮和底线摆放。
        "P.P.P.P.P",
        ".C.....C.",
        ".........",
        "RNBAKABNR"
    };

    // 字符表每行多一位字符串结束符，只复制实际的九个格子。
    Board board{};
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            // 按与视觉相同的行列顺序交付开局，保留棋子编码和空格。
            board[row][col] = rows[row][col];
        }
    }
    return board;
}

// 验证实盘并建立起始盘面、执色与空棋谱。编码有效且将帅各一枚返回 true，否则返回 false。
bool ChessGame::reset(const Board &opening, bool redToMove, bool humanRed)
{
    // 开局必须有一将一帅，每个格子只能使用已知棋子或空格。
    int blackKingCount = 0;
    int redKingCount = 0;
    // 模型类别共用的字符表提供双方棋子的有效编码范围。
    std::string_view symbols = PieceSymbols;

    for (const auto &row : opening)
    {
        for (char piece : row)
        {
            // 每个实盘格子要么为空，要么是可交给引擎识别的棋子。
            bool empty = piece == '.';
            bool knownPiece = symbols.find(piece) != std::string_view::npos;
            if (!empty && !knownPiece)
                return false;

            // 小写 k 是黑将，大写 K 是红帅，分别累计实盘枚数。
            if (piece == 'k')
                ++blackKingCount;
            if (piece == 'K')
                ++redKingCount;
        }
    }

    // 将帅缺失或重复意味着盘面不能作为本局起点。
    if (blackKingCount != 1 || redKingCount != 1)
        return false;

    // 初始盘面留给引擎重放，当前盘面随每一手更新。
    startBoard_ = opening;
    board_ = opening;
    moves_.clear();
    // 保存开局所选的先手与执色，用于分配接下来的动作。
    redToMove_ = redToMove;
    humanRed_ = humanRed;
    // 验证和初始化都已完成，对局进入可继续行棋的状态。
    result_ = Playing;
    return true;
}

//---------一手棋校验区---------
// 将已确认或待预演的 move 应用到传入盘面，写入起点和终点两个格子。
void ChessGame::movePiece(Board &board, const Move &move)
{
    // 棋子移到终点，起点清空。吃子时原来的终点棋子被覆盖。
    char piece = board[move.fromRow][move.fromCol];
    board[move.toRow][move.toCol] = piece;
    board[move.fromRow][move.fromCol] = '.';
}

// 将 move 的四个数字行列与引擎合法表比对，恰好匹配一次才确认。
bool ChessGame::isListed(const MoveList &legal, const Move &move)
{
    // 起点和终点都相同，才算引擎给出的同一手棋。
    int matches = 0;
    for (const Move &choice : legal)
    {
        bool sameSource = choice.fromRow == move.fromRow && choice.fromCol == move.fromCol;
        bool sameTarget = choice.toRow == move.toRow && choice.toCol == move.toCol;
        if (sameSource && sameTarget)
            ++matches;
    }
    // 缺失和重复都无法唯一确认这一手。
    return matches == 1;
}

// 比较手走前后两盘。唯一变化符合合法表时写入 move 并返回 true，实盘有歧义或不合法时返回 false。
bool ChessGame::inferMove(const Board &before, const Board &after, const MoveList &legal, Move &move)
{
    // 起终点先保持未发现，用来识别整盘是否恰好只有两格改变。
    Move candidate;
    for (int row = 0; row < Rows; ++row)
    {
        for (int col = 0; col < Columns; ++col)
        {
            // 同一行列在两帧的棋子相同，就与本手走法无关。
            char previousPiece = before[row][col];
            char currentPiece = after[row][col];
            if (previousPiece == currentPiece)
                continue;

            // 第一个变空的格子记作起点，第二个变空格说明移动不止一枚。
            if (currentPiece == '.')
            {
                if (candidate.fromRow >= 0)
                    return false;

                // 保留原棋子移走的行和列，供后面比对棋子身份。
                candidate.fromRow = row;
                candidate.fromCol = col;
            }
            else
            {
                // 普通走子或吃子都会在终点看到新棋子，只能有一个这样的格子。
                if (candidate.toRow >= 0)
                    return false;

                // 即使覆盖了被吃棋，也用这对数字行列表示同一个终点。
                candidate.toRow = row;
                candidate.toCol = col;
            }
        }
    }

    // 少了起点或终点，只能说明实盘尚未形成完整走法。
    if (candidate.fromRow < 0 || candidate.toRow < 0)
        return false;

    // 原起点的棋子应原样到达终点，红黑颜色和种类都通过字符比对。
    char sourcePiece = before[candidate.fromRow][candidate.fromCol];
    char targetPiece = after[candidate.toRow][candidate.toCol];
    if (sourcePiece != targetPiece)
        return false;

    // 同一手还必须在引擎返回的合法表里唯一匹配。
    if (!isListed(legal, candidate))
        return false;

    // 只把校验完成的走法交给对局层，随后才会更新棋谱。
    move = candidate;
    return true;
}

//---------确认记谱与终局区---------
// 将实盘已确认的一手追加到当前棋局，更新盘面并切换行棋方。
void ChessGame::commit(const Move &move)
{
    moves_.push_back(move);
    movePiece(board_, move);
    redToMove_ = !redToMove_;
}

// 无合法着法时，象棋的困毙和将死都按当前行棋方负处理。
void ChessGame::markNoLegalMoves()
{
    result_ = redToMove_ ? BlackWon : RedWon;
}
} // namespace scara
