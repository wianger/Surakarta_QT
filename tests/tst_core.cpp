// The rules, the game state and the AI: surakarta_core, no window or network.
#include <QTest>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <random>
#include "surakartaagent.h"
#include "surakartacommon.h"

// Built with AddressSanitizer the search runs several times slower: where a test measures how well
// the AI plays in its time, it is given that much more.
#ifdef __SANITIZE_ADDRESS__
constexpr int kSlowdown = 4;
#else
constexpr int kSlowdown = 1;
#endif

namespace {

using Reason = SurakartaIllegalMoveReason;

SurakartaMove M(unsigned fx, unsigned fy, unsigned tx, unsigned ty, PieceColor p) {
    return SurakartaMove({fx, fy}, {tx, ty}, p);
}

// A random legal move, a capture half of the time when there is one (so games end).
SurakartaMove RandomMove(const SurakartaState& s, std::mt19937& rng) {
    const auto moves = s.LegalMoves();
    std::vector<SurakartaMove> captures;
    for (const auto& m : moves)
        if (s.At(m.to) != PieceColor::NONE)
            captures.push_back(m);
    if (!captures.empty() && rng() % 2)
        return captures[rng() % captures.size()];
    return moves[rng() % moves.size()];
}

// Squares a and b are next to each other on a line, or the two ends of a corner arc.
bool Adjacent(SurakartaPosition a, SurakartaPosition b, unsigned n) {
    const int dx = std::abs(int(a.x) - int(b.x)), dy = std::abs(int(a.y) - int(b.y));
    if (dx + dy == 1)
        return true;
    auto edge = [n](unsigned v) { return v == 0 || v == n - 1; };
    // an arc joins (r, e) and (e, r) around the corner (e, e), e on the edge, r on loop r
    const bool corner_x = edge(a.x) && edge(b.y), corner_y = edge(a.y) && edge(b.x);
    const auto ring = [n](unsigned v, unsigned e) { return e == 0 ? v : n - 1 - v; };
    return (corner_x && ring(a.y, b.y) == ring(b.x, a.x)) || (corner_y && ring(a.x, b.x) == ring(b.y, a.y));
}

// The captures the player to move could make.
std::vector<SurakartaMove> Captures(const SurakartaState& s) {
    std::vector<SurakartaMove> captures;
    for (const auto& m : s.LegalMoves())
        if (s.At(m.to) != PieceColor::NONE)
            captures.push_back(m);
    return captures;
}

// After `m`, the opponent could capture nothing.
bool Safe(const SurakartaState& s, const SurakartaMove& m) {
    SurakartaState after = s;
    after.Move(m);
    return after.Info().IsEnd() || Captures(after).empty();
}

}  // namespace

class TestCore : public QObject {
    Q_OBJECT
   private slots:
    void opening() {
        for (unsigned n : {4u, 6u, 8u, 10u}) {
            const SurakartaState s(n, 40);
            QCOMPARE(s.Count(PieceColor::BLACK), 2 * n);
            QCOMPARE(s.Count(PieceColor::WHITE), 2 * n);
            QCOMPARE(s.At({0, 0}), PieceColor::BLACK);  // A1 is Black's corner
            QCOMPARE(s.At({n - 1, n - 1}), PieceColor::WHITE);
            QCOMPARE(s.Info().current_player_, PieceColor::BLACK);
            QCOMPARE(s.MovesPlayed(), 0u);
        }
    }

    // On 4 x 4 nothing can move at the start: every square is taken and each loop meets an own
    // piece first. The window therefore starts at 6.
    void fourIsUnplayable() {
        QVERIFY(SurakartaState(4, 40).LegalMoves().empty());
        for (unsigned n : {6u, 8u, 10u, 26u})
            QVERIFY(!SurakartaState(n, 40).LegalMoves().empty());
    }

    void moveReasons() {
        const SurakartaState s(6, 40);
        const auto B = PieceColor::BLACK, W = PieceColor::WHITE;
        QCOMPARE(s.JudgeMove(M(0, 1, 0, 2, B)), Reason::LEGAL_NON_CAPTURE_MOVE);
        QCOMPARE(s.JudgeMove(M(0, 1, 1, 2, B)), Reason::LEGAL_NON_CAPTURE_MOVE);  // diagonal
        QCOMPARE(s.JudgeMove(M(0, 1, 0, 3, B)), Reason::ILLIGAL_NON_CAPTURE_MOVE);
        QCOMPARE(s.JudgeMove(M(0, 0, 1, 0, B)), Reason::ILLIGAL_NON_CAPTURE_MOVE);  // own piece
        QCOMPARE(s.JudgeMove(M(0, 1, 0, 6, B)), Reason::OUT_OF_BOARD);
        QCOMPARE(s.JudgeMove(M(0, 2, 0, 3, B)), Reason::NOT_PIECE);
        QCOMPARE(s.JudgeMove(M(0, 4, 0, 3, B)), Reason::NOT_PLAYER_PIECE);
        QCOMPARE(s.JudgeMove(M(0, 4, 0, 3, W)), Reason::NOT_PLAYER_TURN);
        QCOMPARE(s.JudgeMove(M(1, 1, 1, 4, B)), Reason::ILLIGAL_CAPTURE_MOVE);  // no arc on the way
    }

    // Every judgement agrees with the legal move list, and every capture has a route along the
    // loops through at least one arc, from the piece to the captured one.
    void judgementsAgree() {
        std::mt19937 rng(1);
        for (unsigned n : {6u, 8u, 10u})
            for (int g = 0; g < 8; g++) {
                SurakartaState s(n, 40);
                while (!s.Info().IsEnd()) {
                    const auto moves = s.LegalMoves();
                    for (unsigned a = 0; a < n * n; a++)
                        for (unsigned b = 0; b < n * n; b++) {
                            const SurakartaMove m({a / n, a % n}, {b / n, b % n}, s.Info().current_player_);
                            const Reason r = s.JudgeMove(m);
                            const bool listed = std::any_of(moves.begin(), moves.end(), [&](const SurakartaMove& x) {
                                return x.from == m.from && x.to == m.to;
                            });
                            QCOMPARE(IsLegalMoveReason(r), listed);
                            if (s.At(m.from) != s.Info().current_player_)
                                continue;  // routes are found for either colour; the rules ask for the mover's
                            const auto route = s.CaptureRoute(m.from, m.to);
                            QCOMPARE(!route.empty(), r == Reason::LEGAL_CAPTURE_MOVE);
                            if (route.empty())
                                continue;
                            QVERIFY(route.front() == m.from && route.back() == m.to);
                            bool arc = false;
                            for (std::size_t k = 1; k < route.size(); k++) {
                                QVERIFY(Adjacent(route[k - 1], route[k], n));
                                const int dx = std::abs(int(route[k].x) - int(route[k - 1].x));
                                const int dy = std::abs(int(route[k].y) - int(route[k - 1].y));
                                arc = arc || dx + dy != 1;
                            }
                            QVERIFY(arc);
                        }
                    s.Move(RandomMove(s, rng));
                }
            }
    }

    // The judgements of 30 fixed random games, as checked against the original rule manager
    // (all from/to pairs of 9351 positions agreed): any change in the rules shows up here.
    void judgementsUnchanged() {
        std::mt19937 rng(2024);
        std::uint64_t hash = 1469598103934665603ull;  // FNV-1a
        for (unsigned n : {6u, 8u, 10u})
            for (int g = 0; g < 10; g++) {
                SurakartaState s(n, 40);
                while (!s.Info().IsEnd()) {
                    for (unsigned a = 0; a < n * n; a++)
                        for (unsigned b = 0; b < n * n; b++) {
                            const SurakartaMove m({a / n, a % n}, {b / n, b % n}, s.Info().current_player_);
                            hash = (hash ^ static_cast<unsigned>(s.JudgeMove(m))) * 1099511628211ull;
                        }
                    const auto r = s.Move(RandomMove(s, rng));
                    hash = (hash ^ (static_cast<unsigned>(r.end_reason_) * 16 + static_cast<unsigned>(r.winner_))) * 1099511628211ull;
                }
            }
        QCOMPARE(hash, std::uint64_t(9104286834621261468ull));
    }

    void endings() {
        {  // a quiet move at the limit ends the game; equal pieces: no winner
            SurakartaState s(6, 3);
            QCOMPARE(s.Move(M(0, 1, 0, 2, PieceColor::BLACK)).end_reason_, SurakartaEndReason::NONE);
            QCOMPARE(s.Move(M(0, 4, 0, 3, PieceColor::WHITE)).end_reason_, SurakartaEndReason::NONE);
            const auto r = s.Move(M(1, 1, 1, 2, PieceColor::BLACK));
            QCOMPARE(r.end_reason_, SurakartaEndReason::STALEMATE);
            QCOMPARE(r.winner_, PieceColor::NONE);
            QCOMPARE(s.MovesPlayed(), 3u);
            QCOMPARE(s.Move(M(1, 4, 1, 3, PieceColor::WHITE)).move_reason_, Reason::GAME_ALREADY_END);
        }
        {  // an illegal move loses and leaves the board as it was
            SurakartaState s(6, 40);
            const auto r = s.Move(M(0, 1, 0, 3, PieceColor::BLACK));
            QCOMPARE(r.end_reason_, SurakartaEndReason::ILLIGAL_MOVE);
            QCOMPARE(r.winner_, PieceColor::WHITE);
            QCOMPARE(s.At({0, 1}), PieceColor::BLACK);
            QCOMPARE(s.MovesPlayed(), 1u);
        }
        {  // a move out of turn: the one who moved loses
            SurakartaState s(6, 40);
            QCOMPARE(s.Move(M(0, 4, 0, 3, PieceColor::WHITE)).winner_, PieceColor::BLACK);
        }
        {  // resignation and timeout come from outside the board
            SurakartaState s(6, 40);
            s.Move(M(0, 1, 0, 2, PieceColor::BLACK));
            s.End(SurakartaEndReason::RESIGN, PieceColor::BLACK);
            QCOMPARE(s.MovesPlayed(), 1u);
            QVERIFY(s.LegalMoves().empty());
        }
    }

    void coordinates() {
        for (unsigned n : {6u, 10u})
            for (unsigned x = 0; x < n; x++)
                for (unsigned y = 0; y < n; y++)
                    QCOMPARE(StringToPosition(PositionToString({x, y})), SurakartaPosition(x, y));
        QCOMPARE(PositionToString({0, 0}), QString("A1"));
        QCOMPARE(PositionToString({5, 5}), QString("F6"));
        QCOMPARE(PositionToString({9, 9}), QString("J10"));
        QCOMPARE(PositionToString({25, 25}), QString("Z26"));
        QCOMPARE(StringToPosition("Z26"), SurakartaPosition(25, 25));
        QCOMPARE(StringToPosition("A01"), SurakartaPosition(0, 0));       // recorded as A1 (GameRecord)
        for (const char* bad : {"", "A", "1A", "A0", "a1", "A1x", "-1"})  // all off the board
            QVERIFY(StringToPosition(bad).x > 100);
        QCOMPARE(EndReasonLetter(SurakartaEndReason::CHECKMATE), 'C');
    }

    // The AI only plays legal moves, keeps to its time, and beats a player that captures when
    // it can and otherwise moves at random.
    void agent() {
        using namespace std::chrono;
        SurakartaAgent agent(milliseconds(30 * kSlowdown));
        std::mt19937 rng(3);
        int wins = 0;
        double longest = 0;
        for (int g = 0; g < 6; g++) {
            SurakartaState s(6, 40);
            const PieceColor me = g % 2 ? PieceColor::WHITE : PieceColor::BLACK;
            while (!s.Info().IsEnd()) {
                SurakartaMove m;
                if (s.Info().current_player_ == me) {
                    const auto start = steady_clock::now();
                    m = agent.CalculateMove(s);
                    longest = std::max(longest, duration<double, std::milli>(steady_clock::now() - start).count());
                    QVERIFY(IsLegalMoveReason(s.JudgeMove(m)));
                } else {
                    m = RandomMove(s, rng);
                }
                s.Move(m);
            }
            wins += s.Info().winner_ == me;
        }
        QVERIFY2(longest < 80 * kSlowdown, qPrintable(QString("a move took %1 ms").arg(longest)));
        QVERIFY(wins >= 5);
    }

    // Above 6 x 6 (where the search leaves quiet moves out near the leaves): from random games,
    // positions where a capture is free (none back), and positions where we cannot capture and
    // some moves leave a capture to the opponent, some not. In 0.1 s the AI takes a capture in
    // the first and leaves nothing to capture in the second, nearly always (it may see a better
    // move, or not see far enough: 1 in 60 free captures passed up on 10 x 10, 3 in 60 on
    // 26 x 26, as measured); it keeps to its time and plays legal moves only.
    void agentLargeBoards() {
        using namespace std::chrono;
        constexpr int kEach = 8, kMissesAllowed = 2;
        for (unsigned n : {10u, 26u}) {
            SurakartaAgent agent(milliseconds(100 * kSlowdown));
            std::mt19937 rng(7);
            int free_captures = 0, escapes = 0, missed_captures = 0, missed_escapes = 0;
            double longest = 0;
            for (int g = 0; g < 40 && (free_captures < kEach || escapes < kEach); g++) {
                SurakartaState s(n, 40);
                while (!s.Info().IsEnd() && (free_captures < kEach || escapes < kEach)) {
                    const auto captures = Captures(s);
                    const bool free = std::any_of(captures.begin(), captures.end(), [&](const auto& c) { return Safe(s, c); });
                    bool escape = false;
                    if (captures.empty()) {  // threatened: some move leaves a capture, some does not
                        const auto moves = s.LegalMoves();
                        const auto safe = std::count_if(moves.begin(), moves.end(), [&](const auto& m) { return Safe(s, m); });
                        escape = safe > 0 && safe < static_cast<long>(moves.size());
                    }
                    if ((free && free_captures < kEach) || (escape && escapes < kEach)) {
                        const auto start = steady_clock::now();
                        const SurakartaMove m = agent.CalculateMove(s);
                        longest = std::max(longest, duration<double, std::milli>(steady_clock::now() - start).count());
                        QVERIFY(IsLegalMoveReason(s.JudgeMove(m)));
                        if (free) {
                            missed_captures += s.At(m.to) == PieceColor::NONE;
                            free_captures++;
                        } else {
                            missed_escapes += !Safe(s, m);
                            escapes++;
                        }
                    }
                    s.Move(RandomMove(s, rng));
                }
            }
            QCOMPARE(free_captures, kEach);  // the positions were found
            QCOMPARE(escapes, kEach);
            QVERIFY2(missed_captures <= kMissesAllowed, qPrintable(QString("n=%1: %2 free captures passed up").arg(n).arg(missed_captures)));
            QVERIFY2(missed_escapes <= kMissesAllowed, qPrintable(QString("n=%1: %2 pieces left to be captured").arg(n).arg(missed_escapes)));
            QVERIFY2(longest < 250 * kSlowdown, qPrintable(QString("n=%1: a move took %2 ms").arg(n).arg(longest)));
        }
    }
};

QTEST_APPLESS_MAIN(TestCore)
#include "tst_core.moc"
