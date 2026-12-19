#include "surakartacore.h"
#include <algorithm>
#include <cstdlib>

SurakartaState::SurakartaState(unsigned int size, unsigned int max_no_capture_round)
    : size_(size), max_no_capture_round_(max_no_capture_round), cells_(std::size_t{size} * size, PieceColor::NONE) {
    for (unsigned int x = 0; x < size; x++)
        for (unsigned int y = 0; y < size; y++)
            if (y < 2)
                Cell({x, y}) = PieceColor::BLACK;
            else if (y >= size - 2)
                Cell({x, y}) = PieceColor::WHITE;
}

unsigned int SurakartaState::Count(PieceColor color) const {
    return static_cast<unsigned int>(std::count(cells_.begin(), cells_.end(), color));
}

SurakartaPosition SurakartaState::LoopSquare(unsigned int ring, unsigned int k) const {
    const unsigned int n = size_, far = n - 1 - ring, j = k % n;
    switch (k / n) {
        case 0:
            return {ring, j};
        case 1:
            return {j, far};
        case 2:
            return {far, n - 1 - j};
        default:
            return {n - 1 - j, ring};
    }
}

std::vector<std::vector<SurakartaPosition>> SurakartaState::CaptureRoutes(SurakartaPosition from) const {
    std::vector<std::vector<SurakartaPosition>> routes;
    const unsigned int n = size_, len = 4 * n;
    const PieceColor own = At(from);
    for (unsigned int ring = 1; ring < n / 2; ring++)
        for (unsigned int start = 0; start < len; start++) {
            if (LoopSquare(ring, start) != from)
                continue;
            for (const unsigned int step : {1u, len - 1}) {  // forward, backward
                std::vector<SurakartaPosition> route{from};
                bool arc = false;
                for (unsigned int i = start, moved = 0; moved < len; moved++) {
                    // Leaving the last square of a line forward, or the first backward, runs along an arc.
                    if (step == 1 ? i % n == n - 1 : i % n == 0)
                        arc = true;
                    i = (i + step) % len;
                    const SurakartaPosition p = LoopSquare(ring, i);
                    route.push_back(p);
                    if (p == from)  // the moving piece has left its square: pass through it
                        continue;
                    const PieceColor color = At(p);
                    if (color == PieceColor::NONE)
                        continue;
                    if (arc && color != own)
                        routes.push_back(route);
                    break;  // the first piece met ends the path, captured or not
                }
            }
        }
    return routes;
}

std::vector<SurakartaPosition> SurakartaState::CaptureRoute(SurakartaPosition from, SurakartaPosition to) const {
    if (!IsInside(from) || !IsInside(to) || At(from) == PieceColor::NONE)
        return {};
    for (std::vector<SurakartaPosition>& route : CaptureRoutes(from))
        if (route.back() == to)
            return std::move(route);
    return {};
}

SurakartaIllegalMoveReason SurakartaState::JudgeMove(const SurakartaMove& move) const {
    const SurakartaPlayer player = info_.current_player_;
    const SurakartaPosition &from = move.from, &to = move.to;
    if (move.player != player)
        return SurakartaIllegalMoveReason::NOT_PLAYER_TURN;
    if (!IsInside(from) || !IsInside(to))
        return SurakartaIllegalMoveReason::OUT_OF_BOARD;

    const PieceColor moving = At(from), target = At(to);
    if (moving == PieceColor::NONE)
        return SurakartaIllegalMoveReason::NOT_PIECE;
    if (moving != player)
        return SurakartaIllegalMoveReason::NOT_PLAYER_PIECE;
    if (target == player)
        return SurakartaIllegalMoveReason::ILLIGAL_NON_CAPTURE_MOVE;

    if (target == PieceColor::NONE) {  // a step to one of the eight neighbouring squares
        const int dx = std::abs(static_cast<int>(from.x) - static_cast<int>(to.x));
        const int dy = std::abs(static_cast<int>(from.y) - static_cast<int>(to.y));
        return std::max(dx, dy) == 1 ? SurakartaIllegalMoveReason::LEGAL_NON_CAPTURE_MOVE
                                     : SurakartaIllegalMoveReason::ILLIGAL_NON_CAPTURE_MOVE;
    }
    return CaptureRoute(from, to).empty() ? SurakartaIllegalMoveReason::ILLIGAL_CAPTURE_MOVE
                                          : SurakartaIllegalMoveReason::LEGAL_CAPTURE_MOVE;
}

std::pair<SurakartaEndReason, SurakartaPlayer> SurakartaState::JudgeEnd(SurakartaIllegalMoveReason reason) const {
    const SurakartaPlayer player = info_.current_player_, opponent = ReverseColor(player);
    if (!IsLegalMoveReason(reason))
        return {SurakartaEndReason::ILLIGAL_MOVE, opponent};

    const unsigned int own = Count(player);
    unsigned int other = Count(opponent);
    const bool capture = reason == SurakartaIllegalMoveReason::LEGAL_CAPTURE_MOVE;
    if (capture)
        other--;
    if (other == 0)
        return {SurakartaEndReason::CHECKMATE, player};

    if (!capture && info_.num_round_ - info_.last_captured_round_ >= max_no_capture_round_) {
        const SurakartaPlayer leader = own > other ? player : own < other ? opponent
                                                                          : SurakartaPlayer::NONE;
        return {SurakartaEndReason::STALEMATE, leader};
    }
    return {SurakartaEndReason::NONE, SurakartaPlayer::NONE};
}

std::vector<SurakartaPosition> SurakartaState::Targets(SurakartaPosition from) const {
    std::vector<SurakartaPosition> targets;
    if (!IsInside(from) || At(from) != info_.current_player_)
        return targets;
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++) {
            const SurakartaPosition p(from.x + dx, from.y + dy);  // wraps to a huge value off the board
            if ((dx || dy) && IsInside(p) && At(p) == PieceColor::NONE)
                targets.push_back(p);
        }
    for (const std::vector<SurakartaPosition>& route : CaptureRoutes(from))
        if (std::find(targets.begin(), targets.end(), route.back()) == targets.end())
            targets.push_back(route.back());
    return targets;
}

std::vector<SurakartaMove> SurakartaState::LegalMoves() const {
    std::vector<SurakartaMove> moves;
    if (info_.IsEnd())
        return moves;
    for (unsigned int x = 0; x < size_; x++)
        for (unsigned int y = 0; y < size_; y++)
            for (const SurakartaPosition& to : Targets({x, y}))
                moves.emplace_back(SurakartaPosition(x, y), to, info_.current_player_);
    return moves;
}

SurakartaMoveResponse SurakartaState::Move(const SurakartaMove& move) {
    if (info_.IsEnd())
        return {SurakartaIllegalMoveReason::GAME_ALREADY_END, info_.end_reason_, info_.winner_};
    const SurakartaIllegalMoveReason reason = JudgeMove(move);
    auto [end_reason, winner] = JudgeEnd(reason);
    if (reason == SurakartaIllegalMoveReason::NOT_PLAYER_TURN && move.player != SurakartaPlayer::NONE)
        winner = ReverseColor(move.player);  // the player who moved out of turn loses
    if (IsLegalMoveReason(reason)) {
        Cell(move.to) = Cell(move.from);
        Cell(move.from) = PieceColor::NONE;
    }
    if (reason == SurakartaIllegalMoveReason::LEGAL_CAPTURE_MOVE)
        info_.last_captured_round_ = info_.num_round_;
    if (IsEndReason(end_reason)) {
        End(end_reason, winner);
    } else {
        info_.current_player_ = ReverseColor(info_.current_player_);
        info_.num_round_++;
    }
    return {reason, end_reason, winner};
}

unsigned int SurakartaState::MovesPlayed() const {
    // num_round_ is the move about to be made, except after a move that ended the game.
    const SurakartaEndReason reason = info_.end_reason_;
    const bool by_move = reason == SurakartaEndReason::CHECKMATE || reason == SurakartaEndReason::STALEMATE ||
                         reason == SurakartaEndReason::ILLIGAL_MOVE;
    return by_move ? info_.num_round_ : info_.num_round_ - 1;
}

void SurakartaState::End(SurakartaEndReason reason, SurakartaPlayer winner) {
    info_.end_reason_ = reason;
    info_.winner_ = winner;
}
