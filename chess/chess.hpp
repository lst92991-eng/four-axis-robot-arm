// 封装象棋盘面、数字棋谱状态机与 Pikafish 棋力引擎会话。
#pragma once
#include <array>
#include <string>
#include <vector>

namespace scara
{
//---------棋盘与走法数据区---------
// 棋盘有 10 行，行号 0 从黑方底线起算，行号 9 是红方底线。
constexpr int Rows = 10;
// 棋盘有 9 列，列号 0～8 按红方视角从左向右。
constexpr int Columns = 9;

// 前七项是黑方，后七项是红方，顺序与识别类别一致。
constexpr char PieceSymbols[] = "kabnrcpKABNRCP";
// 视觉与棋局共用的字符盘面，按 [行][列] 访问，'.' 为空位。
using Board = std::array<std::array<char, Columns>, Rows>;

// 数字行列形式的一手棋，供实盘差分、引擎和取放查表共用。
struct Move
{
    // 起点行号，黑方底线为第 0 行。
    int fromRow = -1;
    // 起点列号，从红方视角左到右。
    int fromCol = -1;
    // 终点行号，同样从黑方底线起算。
    int toRow = -1;
    // 终点列号，同样按红方视角从左向右。
    int toCol = -1;
};

// 有序的数字走法列表，用于本手合法表或按时间保存的棋谱。
using MoveList = std::vector<Move>;

// 对局当前的进度或胜负，供回合循环与操作员显示使用。
enum Result
{
    // 对局尚未结束，可以继续走棋。
    Playing,
    // 红方胜，黑方没有合法着法。
    RedWon,
    // 黑方胜，红方没有合法着法。
    BlackWon
};

//---------棋局状态类---------
class ChessGame
{
public:
    // 按标准开局摆好双方棋子，返回以黑方底线为第 0 行的 10×9 字符盘面。
    static Board initialBoard();
    // 按数字走法修改传入盘面（可用于副本预演），棋子移到终点并清空起点。
    static void movePiece(Board &board, const Move &move);
    // 判断 move 是否在 legal 中恰好出现一次。
    static bool isListed(const MoveList &legal, const Move &move);
    // 比较手走前后两盘，恰好有一组起终点且在 legal 中唯一匹配时写入 move 并返回 true。
    static bool inferMove(const Board &before, const Board &after, const MoveList &legal, Move &move);

    // 校验棋子编码且一将一帅后，建立起始盘面、先手颜色与玩家执色。
    bool reset(const Board &opening, bool redToMove, bool humanRed);
    // 实盘确认后将 move 追加到数字棋谱，更新当前盘面并切换行棋方。
    void commit(const Move &move);
    // 当前行棋方无合法着法时（将死或困毙），将其判负。
    void markNoLegalMoves();

    const Board &startBoard() const { return startBoard_; }
    const Board &board() const { return board_; }
    const MoveList &moves() const { return moves_; }
    bool redToMove() const { return redToMove_; }
    bool humanRed() const { return humanRed_; }
    bool isHumanTurn() const { return redToMove_ == humanRed_; }
    Result result() const { return result_; }

private:
    // 开局确认时的 10 × 9 实盘，供引擎重放历史使用。
    Board startBoard_{};
    // 最后一手确认后的 10 × 9 实盘。
    Board board_{};
    // 已确认的每一步，按数字行列保存。
    MoveList moves_;
    // 当前是否轮到红方走。
    bool redToMove_ = true;
    // 玩家是否执红方。
    bool humanRed_ = true;
    // 进行中、红胜或黑胜。
    Result result_ = Playing;
};

//---------棋力引擎类---------
class ChessEngine
{
public:
    // 保存引擎目录、棋力等级与每手思考预算（毫秒）。
    void configure(std::string engineDir, int skillLevel = 20, int thinkMs = 1000);

    // 启动 Pikafish 重放 game 局面并查询全部合法着法，空表表示无合法着法。
    bool legalMoves(const ChessGame &game, MoveList &legal) const;
    // 按已配置的棋力等级和思考时间搜索电脑应手，写入 best 并返回 true。
    bool bestMove(const ChessGame &game, Move &best) const;

private:
    std::string engineDir_;
    int skillLevel_ = 20;
    int thinkMs_ = 1000;
};
} // namespace scara
