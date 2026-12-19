#ifndef SURAKARTACORE_H
#define SURAKARTACORE_H

// The game itself: board, rules and game state, in plain C++ with no Qt. The window, the
// server and the command-line client all play through SurakartaState.

#include <utility>
#include <vector>

// The values are the protocol's (END_OP sends them as numbers): BLACK 0, WHITE 1, NONE 2.
enum class PieceColor { BLACK,
                        WHITE,
                        NONE,
                        UNKNOWN };

using SurakartaPlayer = PieceColor;

constexpr PieceColor ReverseColor(PieceColor color) {
    switch (color) {
        case PieceColor::BLACK:
            return PieceColor::WHITE;
        case PieceColor::WHITE:
            return PieceColor::BLACK;
        default:
            return color;
    }
}

enum class SurakartaIllegalMoveReason {
    LEGAL,                     // unused
    LEGAL_CAPTURE_MOVE,        // captures an opponent's piece after running along at least one arc
    LEGAL_NON_CAPTURE_MOVE,    // a step to an empty neighbouring square
    ILLIGAL,                   // unused
    NOT_PLAYER_TURN,           // the move is not by the player whose turn it is
    OUT_OF_BOARD,              // from or to is off the board
    NOT_PIECE,                 // there is no piece on from
    NOT_PLAYER_PIECE,          // the piece on from is the opponent's
    ILLIGAL_CAPTURE_MOVE,      // to holds an opponent's piece that no arc path from `from` reaches
    ILLIGAL_NON_CAPTURE_MOVE,  // otherwise
    GAME_ALREADY_END,          // unused
    GAME_NOT_START,            // unused
    TIMEOUT
};

// The values are the protocol's (END_OP sends them as numbers).
enum class SurakartaEndReason {
    NONE,       // not over
    STALEMATE,  // too many moves without a capture
    CHECKMATE,  // all of one player's pieces are captured
    TRAPPED,    // unused
    RESIGN,
    TIMEOUT,
    ILLIGAL_MOVE,  // the loser made an illegal move
};

constexpr bool IsLegalMoveReason(SurakartaIllegalMoveReason reason) {
    return reason == SurakartaIllegalMoveReason::LEGAL || reason == SurakartaIllegalMoveReason::LEGAL_CAPTURE_MOVE ||
           reason == SurakartaIllegalMoveReason::LEGAL_NON_CAPTURE_MOVE;
}

constexpr bool IsEndReason(SurakartaEndReason reason) {
    return reason != SurakartaEndReason::NONE;
}

/// The letter that ends a game record ("A1-B2 ... C#"): S, C, R, T or I.
constexpr char EndReasonLetter(SurakartaEndReason reason) {
    switch (reason) {
        case SurakartaEndReason::STALEMATE:
            return 'S';
        case SurakartaEndReason::CHECKMATE:
            return 'C';
        case SurakartaEndReason::RESIGN:
            return 'R';
        case SurakartaEndReason::TIMEOUT:
            return 'T';
        case SurakartaEndReason::ILLIGAL_MOVE:
            return 'I';
        default:
            return '?';
    }
}

struct SurakartaPosition {
    unsigned int x;  // column, 0 = A
    unsigned int y;  // row, 0 = Black's side
    SurakartaPosition(unsigned int x = 0, unsigned int y = 0)
        : x(x), y(y) {}
    bool operator==(const SurakartaPosition& rhs) const { return x == rhs.x && y == rhs.y; }
    bool operator!=(const SurakartaPosition& rhs) const { return !(*this == rhs); }
};

struct SurakartaMove {
    SurakartaPosition from;
    SurakartaPosition to;
    SurakartaPlayer player;
    SurakartaMove()
        : from(-1, -1), to(-1, -1), player(SurakartaPlayer::NONE) {}
    SurakartaMove(SurakartaPosition from, SurakartaPosition to, SurakartaPlayer player)
        : from(from), to(to), player(player) {}
};

struct SurakartaGameInfo {
    SurakartaPlayer current_player_ = SurakartaPlayer::BLACK;
    unsigned int num_round_ = 1;  // the move about to be made, counted from 1
    unsigned int last_captured_round_ = 0;
    SurakartaEndReason end_reason_ = SurakartaEndReason::NONE;
    SurakartaPlayer winner_ = SurakartaPlayer::NONE;

    bool IsEnd() const { return IsEndReason(end_reason_); }
};

struct SurakartaMoveResponse {
    SurakartaIllegalMoveReason move_reason_;
    SurakartaEndReason end_reason_ = SurakartaEndReason::NONE;
    SurakartaPlayer winner_ = SurakartaPlayer::NONE;

    bool IsLegal() const { return IsLegalMoveReason(move_reason_); }
    bool IsEnd() const { return IsEndReason(end_reason_); }
};

/// A game in progress: the board, whose turn it is and how it ended.
class SurakartaState {
   public:
    /// The opening position: Black on rows 1-2, White on the last two rows.
    explicit SurakartaState(unsigned int size = 6, unsigned int max_no_capture_round = 40);

    unsigned int Size() const { return size_; }
    unsigned int MaxNoCaptureRound() const { return max_no_capture_round_; }
    bool IsInside(SurakartaPosition p) const { return p.x < size_ && p.y < size_; }
    PieceColor At(SurakartaPosition p) const { return cells_[p.x * size_ + p.y]; }
    unsigned int Count(PieceColor color) const;
    const SurakartaGameInfo& Info() const { return info_; }
    /// Moves made so far, an illegal last move included.
    unsigned int MovesPlayed() const;

    SurakartaIllegalMoveReason JudgeMove(const SurakartaMove& move) const;
    /// How the game ends if the current player makes a move judged `reason`; NONE if it goes on.
    std::pair<SurakartaEndReason, SurakartaPlayer> JudgeEnd(SurakartaIllegalMoveReason reason) const;
    /// Squares the current player's piece on `from` can move to.
    std::vector<SurakartaPosition> Targets(SurakartaPosition from) const;
    std::vector<SurakartaMove> LegalMoves() const;
    /// The squares a capture from `from` to `to` passes through, both included, along the loop
    /// and direction where `to` is the first piece met after an arc; empty if there is none.
    std::vector<SurakartaPosition> CaptureRoute(SurakartaPosition from, SurakartaPosition to) const;

    /// Judges the move, plays it if legal and moves on to the next turn, or ends the game.
    /// An illegal move ends the game: the board is left as it was and the player who made it
    /// loses (a move out of turn included).
    SurakartaMoveResponse Move(const SurakartaMove& move);
    /// Ends the game for a reason outside the board: a resignation or a timeout.
    void End(SurakartaEndReason reason, SurakartaPlayer winner);

   private:
    PieceColor& Cell(SurakartaPosition p) { return cells_[p.x * size_ + p.y]; }
    /// Square k of loop `ring`: four lines of `size_` squares with an arc between lines.
    SurakartaPosition LoopSquare(unsigned int ring, unsigned int k) const;
    /// Every capture route from `from`, each ending on the piece it captures.
    std::vector<std::vector<SurakartaPosition>> CaptureRoutes(SurakartaPosition from) const;

    unsigned int size_;
    unsigned int max_no_capture_round_;
    std::vector<PieceColor> cells_;
    SurakartaGameInfo info_;
};

#endif  // SURAKARTACORE_H
