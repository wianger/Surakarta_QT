#ifndef SURAKARTAAGENT_H
#define SURAKARTAAGENT_H

#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <random>
#include <vector>
#include "surakartacore.h"

/// The AI: alpha-beta search over a copy of the board, deepening until the time budget runs
/// out, with quiescence search on captures, a transposition table, and an evaluation of
/// material plus mobility (up to 6 x 6) or possible captures (larger boards).
/// It is selective, so that large boards with hundreds of moves are still searched a few moves
/// deep: moves are ordered (the table's move, captures, killers, history), only the first gets
/// a full window (principal variation search), late quiet moves are searched less deep unless
/// they surprise, and a null move cuts positions that stay good even after passing. Near the
/// leaves only a few quiet moves are tried besides those that escape or threaten a capture.
/// Not thread-safe: one search at a time per agent.
class SurakartaAgent {
   public:
    explicit SurakartaAgent(std::chrono::milliseconds time_budget = std::chrono::milliseconds(200));

    /// A move for the player whose turn it is; any move if none is legal (it loses either way).
    SurakartaMove CalculateMove(const SurakartaState& state);

    std::chrono::milliseconds time_budget_;  // per move

   private:
    using Cells = std::vector<PieceColor>;  // the board, square x * n + y
    struct Step {
        unsigned int from, to;
        bool capture;
        bool relevant = false;  // a quiet move that escapes a capture or threatens one (see Order)
    };
    struct Entry {  // transposition table slot
        std::uint64_t key = 0;
        int score = 0, depth = -1;
        enum : std::uint8_t { EXACT,
                              LOWER,
                              UPPER } bound = EXACT;
        Step best{0, 0, false};
    };
    struct Timeout : std::exception {};  // thrown out of the search when its time is up

    std::vector<Step> Moves(const Cells& cells, PieceColor color, bool captures_only = false) const;
    /// Appends the captures of the piece of `color` on `from` (each target once).
    void Captures(const Cells& cells, unsigned int from, PieceColor color, std::vector<Step>& moves) const;
    int Evaluate(const Cells& cells, PieceColor color) const;
    /// Negamax with alpha-beta: the score for `color`, to move. `quiet` counts the moves since
    /// the last capture (num_round_ - last_captured_round_); it decides a draw by the limit,
    /// so it is part of the transposition table's key.
    int Search(Cells& cells, std::uint64_t key, PieceColor color, int depth, int ply, unsigned int quiet, int alpha, int beta, bool null_ok = true);
    /// Marks the relevant quiet moves: those of a piece that could be captured, and those after
    /// which the piece moved could capture.
    void Classify(Cells& cells, std::vector<Step>& moves, PieceColor color) const;
    /// The order to try `moves` in: `first` (the table's move), captures, relevant moves,
    /// killers, history.
    void Order(std::vector<Step>& moves, PieceColor color, int ply, const Step* first) const;
    /// A quiet move that cut off the search at `ply`.
    void Reward(const Step& m, PieceColor color, int ply, int depth);
    int Quiesce(Cells& cells, PieceColor color, int ply, int alpha, int beta);
    /// The score after `m` (already made) for its mover, searched `depth` further.
    int Child(Cells& cells, std::uint64_t key, const Step& m, PieceColor color, int depth, int ply, unsigned int quiet, int alpha, int beta);
    std::uint64_t Key(const Cells& cells, PieceColor color) const;
    void CheckTime();
    void Prepare(unsigned int n);  // the tables below, for this board size

    unsigned int n_ = 0, max_quiet_ = 0;
    std::vector<std::vector<unsigned int>> loops_;                        // squares of each loop, in travel order
    std::vector<std::vector<std::pair<unsigned int, unsigned int>>> on_;  // per square: (loop, index) where it lies
    std::vector<std::vector<unsigned int>> neighbours_;                   // per square: the up to 8 around it
    std::vector<std::uint64_t> zobrist_;                                  // [square][color], then the side to move
    std::vector<std::uint64_t> quiet_keys_;                               // per value of `quiet`
    std::vector<Entry> table_;
    std::vector<std::array<Step, 2>> killers_;  // per ply
    std::vector<int> history_;                  // [color][from][to]: depth² of the cut-offs it caused
    std::chrono::steady_clock::time_point deadline_;
    std::mt19937 random_;  // its own: agents of different windows search at the same time
};

#endif  // SURAKARTAAGENT_H
