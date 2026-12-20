#include "surakartaagent.h"
#include <algorithm>
#include <cstdlib>
#include <random>

namespace {

constexpr int kInf = 1'000'000'000;
constexpr int kWin = 1'000'000;                // a won position, less the plies needed to reach it
constexpr int kPiece = 100;                    // one piece of material
constexpr int kMobility = 2;                   // one legal move
constexpr int kThreat = 10;                    // one capture that could be made (above 6 x 6)
constexpr unsigned int kMobilityMaxBoard = 6;  // measured: mobility helps on 6x6, loses depth on 10x10
constexpr std::size_t kTableSize = 1 << 20;
constexpr int kMaxPly = 128;
constexpr int kNullReduction = 2;      // a null move is searched this much shallower than a move
constexpr std::size_t kFullMoves = 3;  // moves searched to full depth before reductions start
constexpr int kPlainMoves = 4;         // per depth left, plain quiet moves tried near the leaves

// A won or lost score counts the plies from the root; the table keeps it from the position
// stored, so that it holds wherever the position is met again.
bool IsMate(int score) {
    return score >= kWin - kMaxPly || score <= -kWin + kMaxPly;
}
int ToTable(int score, int ply) {
    return !IsMate(score) ? score : score > 0 ? score + ply
                                              : score - ply;
}
int FromTable(int score, int ply) {
    return !IsMate(score) ? score : score > 0 ? score - ply
                                              : score + ply;
}

// The seed of the AI's choice among equal moves: CUSTOM_SEED when set (the course's way to replay
// a game), otherwise random.
unsigned int Seed() {
    if (const char* text = std::getenv("CUSTOM_SEED"); text && *text) {
        char* end = nullptr;
        const unsigned long seed = std::strtoul(text, &end, 10);
        if (*end == '\0')
            return static_cast<unsigned int>(seed);
    }
    return std::random_device{}();
}

PieceColor Opponent(PieceColor color) {
    return color == PieceColor::BLACK ? PieceColor::WHITE : PieceColor::BLACK;
}

int Material(const std::vector<PieceColor>& cells, PieceColor color) {
    return static_cast<int>(std::count(cells.begin(), cells.end(), color)) -
           static_cast<int>(std::count(cells.begin(), cells.end(), Opponent(color)));
}

}  // namespace

SurakartaAgent::SurakartaAgent(std::chrono::milliseconds time_budget)
    : time_budget_(time_budget), random_(Seed()) {}

void SurakartaAgent::Prepare(unsigned int n) {
    n_ = n;
    loops_.clear();
    on_.assign(std::size_t{n} * n, {});
    neighbours_.assign(std::size_t{n} * n, {});
    for (unsigned int ring = 1; ring < n / 2; ring++) {
        // Four lines of n squares, an arc between consecutive lines (as in the rules).
        const unsigned int far = n - 1 - ring;
        std::vector<unsigned int> loop;
        loop.reserve(std::size_t{4} * n);
        for (unsigned int k = 0; k < n; k++)
            loop.push_back(ring * n + k);
        for (unsigned int k = 0; k < n; k++)
            loop.push_back(k * n + far);
        for (unsigned int k = n; k-- > 0;)
            loop.push_back(far * n + k);
        for (unsigned int k = n; k-- > 0;)
            loop.push_back(k * n + ring);
        for (unsigned int i = 0; i < loop.size(); i++)
            on_[loop[i]].emplace_back(loops_.size(), i);
        loops_.push_back(std::move(loop));
    }
    for (unsigned int sq = 0; sq < n * n; sq++) {
        const int x = sq / n, y = sq % n;
        for (int dx = -1; dx <= 1; dx++)
            for (int dy = -1; dy <= 1; dy++) {
                const int tx = x + dx, ty = y + dy;
                if ((dx || dy) && tx >= 0 && ty >= 0 && tx < static_cast<int>(n) && ty < static_cast<int>(n))
                    neighbours_[sq].push_back(tx * n + ty);
            }
    }
    std::mt19937_64 random(20240318);
    zobrist_.assign(2 * n * n + 1, 0);
    for (auto& z : zobrist_)
        z = random();
    quiet_keys_.clear();
    table_.assign(kTableSize, Entry{});
    history_.assign(std::size_t{2} * n * n * n * n, 0);
}

std::vector<SurakartaAgent::Step> SurakartaAgent::Moves(const Cells& cells, PieceColor color, bool captures_only) const {
    const unsigned int n = n_;
    std::vector<Step> moves;
    for (unsigned int from = 0; from < n * n; from++) {
        if (cells[from] != color)
            continue;
        if (!captures_only)
            for (const unsigned int to : neighbours_[from])
                if (cells[to] == PieceColor::NONE)
                    moves.push_back({from, to, false});
        Captures(cells, from, color, moves);
    }
    return moves;
}

void SurakartaAgent::Captures(const Cells& cells, unsigned int from, PieceColor color, std::vector<Step>& moves) const {
    const unsigned int n = n_;
    const std::size_t first_capture = moves.size();
    for (const auto& [l, start] : on_[from]) {  // along each loop through `from`, both ways
        const std::vector<unsigned int>& loop = loops_[l];
        const unsigned int len = loop.size();
        for (const unsigned int step : {1u, len - 1}) {
            bool arc = false;
            for (unsigned int i = start, moved = 0; moved < len; moved++) {
                if (step == 1 ? i % n == n - 1 : i % n == 0)  // leaving a line's end: an arc
                    arc = true;
                i = (i + step) % len;
                const unsigned int to = loop[i];
                if (to == from || cells[to] == PieceColor::NONE)
                    continue;
                const bool fresh = std::none_of(moves.begin() + first_capture, moves.end(),
                                                [to](const Step& s) { return s.to == to; });
                if (arc && cells[to] != color && fresh)
                    moves.push_back({from, to, true});
                break;
            }
        }
    }
}

int SurakartaAgent::Evaluate(const Cells& cells, PieceColor color) const {
    if (n_ > kMobilityMaxBoard) {
        // Generating both sides' moves at every leaf costs more depth than it gains here, but their
        // captures alone are cheap, and without them nothing leads towards a capture: on 10 x 10
        // the no-capture limit could end a game before the first capture.
        const int threats = static_cast<int>(Moves(cells, color, true).size()) - static_cast<int>(Moves(cells, Opponent(color), true).size());
        return kPiece * Material(cells, color) + kThreat * threats;
    }
    const int mobility = static_cast<int>(Moves(cells, color).size()) - static_cast<int>(Moves(cells, Opponent(color)).size());
    return kPiece * Material(cells, color) + kMobility * mobility;
}

std::uint64_t SurakartaAgent::Key(const Cells& cells, PieceColor color) const {
    std::uint64_t key = color == PieceColor::BLACK ? zobrist_.back() : 0;
    for (std::size_t sq = 0; sq < cells.size(); sq++)
        if (cells[sq] != PieceColor::NONE)
            key ^= zobrist_[2 * sq + (cells[sq] == PieceColor::BLACK)];
    return key;
}

void SurakartaAgent::CheckTime() {
    // Reading the clock costs far less than a node (which generates moves), so check at every
    // one: a deadline is then overrun by one node at most.
    if (std::chrono::steady_clock::now() > deadline_)
        throw Timeout{};
}

int SurakartaAgent::Quiesce(Cells& cells, PieceColor color, int ply, int alpha, int beta) {
    CheckTime();
    const PieceColor other = Opponent(color);
    if (std::count(cells.begin(), cells.end(), color) == 0)  // the last move took our last piece
        return -kWin + ply;
    const int stand = Evaluate(cells, color);  // not capturing is always an option
    if (stand >= beta)
        return stand;
    alpha = std::max(alpha, stand);
    int best = stand;
    for (const Step& m : Moves(cells, color, true)) {  // every capture removes a piece: this ends
        cells[m.to] = color;
        cells[m.from] = PieceColor::NONE;
        const int score = -Quiesce(cells, other, ply + 1, -beta, -alpha);
        cells[m.from] = color;
        cells[m.to] = other;
        best = std::max(best, score);
        alpha = std::max(alpha, score);
        if (alpha >= beta)
            break;
    }
    return best;
}

int SurakartaAgent::Child(Cells& cells, std::uint64_t key, const Step& m, PieceColor color, int depth, int ply, unsigned int quiet, int alpha, int beta) {
    if (!m.capture && quiet >= max_quiet_) {  // this move ends the game: more pieces wins
        const int diff = Material(cells, color);
        return diff > 0 ? kWin - ply - 1 : diff < 0 ? -kWin + ply + 1
                                                    : 0;
    }
    const int c = color == PieceColor::BLACK;
    std::uint64_t child = key ^ zobrist_.back() ^ zobrist_[2 * m.from + c] ^ zobrist_[2 * m.to + c];
    if (m.capture)
        child ^= zobrist_[2 * m.to + 1 - c];
    return -Search(cells, child, Opponent(color), depth - 1, ply + 1, m.capture ? 1 : quiet + 1, -beta, -alpha);
}

void SurakartaAgent::Classify(Cells& cells, std::vector<Step>& moves, PieceColor color) const {
    std::vector<Step> threats = Moves(cells, Opponent(color), true);
    std::vector<Step> after;
    for (Step& m : moves) {
        if (m.capture)
            continue;
        m.relevant = std::any_of(threats.begin(), threats.end(), [&](const Step& t) { return t.to == m.from; });
        if (!m.relevant) {
            cells[m.to] = color;
            cells[m.from] = PieceColor::NONE;
            after.clear();
            Captures(cells, m.to, color, after);
            cells[m.from] = color;
            cells[m.to] = PieceColor::NONE;
            m.relevant = !after.empty();
        }
    }
}

void SurakartaAgent::Order(std::vector<Step>& moves, PieceColor color, int ply, const Step* first) const {
    const std::size_t nn = std::size_t{n_} * n_, side = (color == PieceColor::BLACK) * nn * nn;
    const auto& killers = killers_[std::min(ply, kMaxPly - 1)];
    auto rank = [&](const Step& s) -> long long {
        if (first && s.from == first->from && s.to == first->to)
            return 1LL << 40;
        if (s.capture)
            return 1LL << 39;
        if (s.relevant)
            return (1LL << 38) + history_[side + s.from * nn + s.to];
        for (int k = 0; k < 2; k++)
            if (s.from == killers[k].from && s.to == killers[k].to)
                return (1LL << 37) - k;
        return history_[side + s.from * nn + s.to];
    };
    std::vector<std::pair<long long, Step>> ranked;
    ranked.reserve(moves.size());
    for (const Step& s : moves)
        ranked.emplace_back(rank(s), s);
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (std::size_t i = 0; i < moves.size(); i++)
        moves[i] = ranked[i].second;
}

void SurakartaAgent::Reward(const Step& m, PieceColor color, int ply, int depth) {
    if (m.capture)
        return;  // captures come first anyway
    auto& killers = killers_[std::min(ply, kMaxPly - 1)];
    if (killers[0].from != m.from || killers[0].to != m.to) {
        killers[1] = killers[0];
        killers[0] = m;
    }
    const std::size_t nn = std::size_t{n_} * n_;
    history_[(color == PieceColor::BLACK) * nn * nn + m.from * nn + m.to] += depth * depth;
}

int SurakartaAgent::Search(Cells& cells, std::uint64_t key, PieceColor color, int depth, int ply, unsigned int quiet, int alpha, int beta, bool null_ok) {
    CheckTime();
    if (std::count(cells.begin(), cells.end(), color) == 0)  // the last move took our last piece
        return -kWin + ply;
    if (depth <= 0)
        return Quiesce(cells, color, ply, alpha, beta);

    const std::uint64_t slot_key = key ^ quiet_keys_[std::min<std::size_t>(quiet, quiet_keys_.size() - 1)];
    Entry& slot = table_[slot_key % kTableSize];
    const bool hit = slot.key == slot_key;
    const Step table_move = slot.best;  // copied: the searches below may reuse the slot
    if (hit && slot.depth >= depth) {
        const int score = FromTable(slot.score, ply);
        if (slot.bound == Entry::EXACT || (slot.bound == Entry::LOWER && score >= beta) ||
            (slot.bound == Entry::UPPER && score <= alpha))
            return score;
    }

    std::vector<Step> moves = Moves(cells, color);
    if (moves.empty())  // no legal move: the next move would be illegal and lose
        return -kWin + ply;
    const bool pv = beta - alpha > 1;

    // Null move: if passing still leaves us at or above beta, searched shallower, a real move
    // would too, unless every move hurts (zugzwang, rare in Surakarta). Not twice in a row, not near
    // the end of the game, and not when the no-capture limit is close (passing changes it).
    if (null_ok && !pv && depth > kNullReduction && beta < kWin - kMaxPly && beta > -kWin + kMaxPly &&
        quiet + depth < max_quiet_ && Evaluate(cells, color) >= beta) {
        const int score = -Search(cells, key ^ zobrist_.back(), Opponent(color), depth - 1 - kNullReduction, ply + 1, quiet,
                                  -beta, -beta + 1, false);
        if (score >= beta)
            return score;
    }

    if (n_ > kMobilityMaxBoard)  // measured: on 6 x 6 full width is better, and deep enough
        Classify(cells, moves, color);
    Order(moves, color, ply, hit ? &table_move : nullptr);
    const int original_alpha = alpha;
    int best = -kInf;
    Step best_move = moves.front();
    int plain = 0;  // quiet moves tried that are not relevant
    for (std::size_t i = 0; i < moves.size(); i++) {
        const Step& m = moves[i];
        if (!m.capture && !m.relevant && i > 0) {
            // Near the leaves, outside the principal variation, only the best few by history.
            if (!pv && depth <= 2 && n_ > kMobilityMaxBoard && plain >= kPlainMoves * depth)
                continue;
            plain++;
        }
        const PieceColor taken = cells[m.to];
        cells[m.to] = color;
        cells[m.from] = PieceColor::NONE;
        int score;
        if (i == 0) {
            score = Child(cells, key, m, color, depth, ply, quiet, alpha, beta);
        } else {
            // Late quiet moves: shallower first; any move after the first: a null window first.
            int reduction = 0;
            if (depth >= 3 && i >= kFullMoves && !m.capture && !m.relevant)
                reduction = i >= 3 * kFullMoves && depth >= 5 ? 2 : 1;
            score = Child(cells, key, m, color, depth - reduction, ply, quiet, alpha, alpha + 1);
            if (score > alpha && reduction > 0)
                score = Child(cells, key, m, color, depth, ply, quiet, alpha, alpha + 1);
            if (score > alpha && score < beta)
                score = Child(cells, key, m, color, depth, ply, quiet, alpha, beta);
        }
        cells[m.from] = color;
        cells[m.to] = taken;
        if (score > best) {
            best = score;
            best_move = m;
        }
        alpha = std::max(alpha, score);
        if (alpha >= beta) {
            Reward(m, color, ply, depth);
            break;
        }
    }
    Entry& store = table_[slot_key % kTableSize];
    store = {slot_key, ToTable(best, ply), depth,
             best <= original_alpha ? Entry::UPPER : best >= beta ? Entry::LOWER
                                                                  : Entry::EXACT,
             best_move};
    return best;
}

SurakartaMove SurakartaAgent::CalculateMove(const SurakartaState& state) {
    deadline_ = std::chrono::steady_clock::now() + time_budget_;  // setting up the tables counts too
    const unsigned int n = state.Size();
    const PieceColor me = state.Info().current_player_;
    if (n != n_)
        Prepare(n);                                    // an empty table too
    else if (state.MaxNoCaptureRound() != max_quiet_)  // the scores stored were for another limit
        std::fill(table_.begin(), table_.end(), Entry{});
    max_quiet_ = state.MaxNoCaptureRound();
    if (quiet_keys_.size() != max_quiet_ + 2) {  // 0 .. max_quiet_ + 1
        std::mt19937_64 random(1234567);
        quiet_keys_.assign(max_quiet_ + 2, 0);
        for (auto& z : quiet_keys_)
            z = random();
    }
    Cells cells(std::size_t{n} * n);
    for (unsigned int x = 0; x < n; x++)
        for (unsigned int y = 0; y < n; y++)
            cells[x * n + y] = state.At({x, y});

    std::vector<Step> moves = Moves(cells, me);
    if (moves.empty())  // nothing legal: any move loses the same way
        return SurakartaMove({0, 0}, {0, 0}, me);
    std::shuffle(moves.begin(), moves.end(), random_);  // random among equals
    if (n > kMobilityMaxBoard)
        Classify(cells, moves, me);
    std::stable_partition(moves.begin(), moves.end(), [](const Step& s) { return s.capture || s.relevant; });

    killers_.assign(kMaxPly, {Step{0, 0, false}, Step{0, 0, false}});
    for (int& h : history_)  // the last move's experience, worth less now
        h /= 8;
    const std::uint64_t key = Key(cells, me);
    const unsigned int quiet = state.Info().num_round_ - state.Info().last_captured_round_;
    Step choice = moves.front();
    try {
        for (int depth = 1; depth <= 64; depth++) {  // iterative deepening: keep the last finished depth
            int best = -kInf, alpha = -kInf;
            Step best_move = choice;
            // Search last depth's choice first, so alpha-beta has a good bound early.
            std::rotate(moves.begin(),
                        std::find_if(moves.begin(), moves.end(),
                                     [&](const Step& s) { return s.from == choice.from && s.to == choice.to; }),
                        moves.end());
            for (std::size_t i = 0; i < moves.size(); i++) {
                const Step& m = moves[i];
                const PieceColor taken = cells[m.to];
                cells[m.to] = me;
                cells[m.from] = PieceColor::NONE;
                // The first in full; the others need only show they are no better, unless they are.
                // Plain quiet moves one move shallower first.
                const int reduction = depth >= 2 && i >= kFullMoves && !m.capture && !m.relevant ? 1 : 0;
                int score = i == 0 ? -kInf : Child(cells, key, m, me, depth - reduction, 0, quiet, alpha, alpha + 1);
                if (score > alpha && reduction > 0)
                    score = Child(cells, key, m, me, depth, 0, quiet, alpha, alpha + 1);
                if (i == 0 || score > alpha)
                    score = Child(cells, key, m, me, depth, 0, quiet, alpha, kInf);
                cells[m.from] = me;
                cells[m.to] = taken;
                if (score > best) {
                    best = score;
                    best_move = m;
                }
                alpha = std::max(alpha, score);
            }
            choice = best_move;
            // A win found is kept. A loss is final up to 6 x 6 only: above, quiet moves were left
            // out near the leaves, and a defence may be among them, so search on.
            if (best >= kWin - kMaxPly || (best <= -kWin + kMaxPly && n <= kMobilityMaxBoard))
                break;
        }
    } catch (const Timeout&) {  // NOLINT(bugprone-empty-catch): running out of time is how the search stops
        // keep the choice of the last depth searched in full
    }
    return SurakartaMove({choice.from / n, choice.from % n}, {choice.to / n, choice.to % n}, me);
}
