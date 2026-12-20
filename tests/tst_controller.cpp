// GameController, what the window shows and does: clicks, local games, the record and its
// replay, the settlement, the AI on its worker thread, and online games through the referee.
#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <memory>
#include <random>
#include "gamecontroller.h"
#include "surakartaserver.h"

namespace {

QString Read(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

QString Cells(const GameController& g) {
    QString s;
    for (const QVariant& v : g.cells())
        s += QString::number(v.toInt());
    return s;
}

// Plays a move the way a player does: the piece, then its target.
void Click(GameController& g, const SurakartaMove& m) {
    g.clickSquare(m.from.x, m.from.y);
    g.clickSquare(m.to.x, m.to.y);
}

SurakartaMove RandomMove(const SurakartaState& s, std::mt19937& rng) {
    const auto moves = s.LegalMoves();
    for (const auto& m : moves)
        if (s.At(m.to) != PieceColor::NONE && rng() % 2)
            return m;
    return moves[rng() % moves.size()];
}

}  // namespace

class TestController : public QObject {
    Q_OBJECT
    QTemporaryDir dir_;
    QString Record() const { return Read(dir_.filePath("record/client/Team_7.txt")); }

   private slots:
    void settingsChecked() {
        GameController g(dir_.path(), nullptr);
        QVERIFY(!g.flipped());
        for (int size : {0, 2, 4, 5, 27, 28})
            QVERIFY(!g.startLocal(size, 3, 40).isEmpty());
        QVERIFY(!g.startLocal(6, 0, 40).isEmpty());
        QVERIFY(!g.startOnline("127.0.0.1", 10086, "a b", "", "1").isEmpty());
        QVERIFY(!g.startOnline("127.0.0.1", 10086, "A", "RED", "1").isEmpty());
        QVERIFY(!g.startOnline("127.0.0.1", 10086, "A", "", "256").isEmpty());
        QVERIFY(!g.startOnline("127.0.0.1", 0, "A", "", "1").isEmpty());
        QCOMPARE(g.mode(), int(GameController::Idle));
        QVERIFY(g.startLocal(8, 3, 40).isEmpty());
        QCOMPARE(g.boardSize(), 8);
        QVERIFY(g.startLocal(26, 3, 40).isEmpty());  // up to Z
    }

    // Only legal moves can be clicked: a misclick changes or clears the selection, never loses.
    void misclicks() {
        GameController g(dir_.path(), nullptr);
        g.startLocal(6, 30, 40);
        g.clickSquare(0, 2);  // an empty square
        QCOMPARE(g.selected(), -1);
        g.clickSquare(0, 4);  // White's piece in Black's turn
        QCOMPARE(g.selected(), -1);
        g.clickSquare(0, 1);  // Black's piece
        QCOMPARE(g.selected(), 1 * 6 + 0);
        QVERIFY(!g.targets().isEmpty());
        g.clickSquare(3, 3);  // not one of its targets
        QCOMPARE(g.selected(), -1);
        g.clickSquare(1, 1);
        g.clickSquare(2, 1);  // another of our pieces: selects it instead
        QCOMPARE(g.selected(), 1 * 6 + 2);
        QVERIFY(g.playing());
        QCOMPARE(g.State()->Info().num_round_, 1u);
        QSignalSpy moved(&g, &GameController::moved);
        g.clickSquare(2, 2);  // a target
        QCOMPARE(moved.count(), 1);
        QCOMPARE(g.State()->Info().num_round_, 2u);
        QCOMPARE(g.turn(), QString("WHITE"));
        QCOMPARE(g.cells()[2 * 6 + 2].toInt(), int(PieceColor::BLACK));
        QCOMPARE(g.cells()[1 * 6 + 2].toInt(), int(PieceColor::NONE));
    }

    // The animated route: a step, straight or diagonal, is a straight line between the two
    // squares; a capture's route follows its loop and so leaves the board around a corner.
    void routes() {
        GameController g(dir_.path(), nullptr);
        QSignalSpy moved(&g, &GameController::moved);
        g.startLocal(6, 30, 40);
        Click(g, SurakartaMove({1, 1}, {2, 2}, PieceColor::BLACK));  // diagonal
        Click(g, SurakartaMove({0, 4}, {0, 3}, PieceColor::WHITE));  // straight
        QCOMPARE(moved.count(), 2);
        for (const auto& call : moved) {
            const QVariantList route = call[1].toList();
            for (const QVariant& point : route) {
                const QPointF p = point.toPointF();
                QVERIFY(p.x() >= 0 && p.y() >= 0 && p.x() <= 5 && p.y() <= 5);  // never off the board
            }
            QVERIFY(route.size() == 2);
        }
        QVERIFY(moved[0][3].toInt() >= 350);  // a step is still seen
        // The second came during the first's animation: it waits, twice as fast (0.2 s at least).
        QVERIFY(moved[1][3].toInt() >= 200 && moved[1][3].toInt() < 350);  // below any step's own
        std::mt19937 rng(9);
        bool arc = false;  // play on until a capture leaves the board on its way
        for (int i = 0; i < 300 && !arc && g.playing(); i++) {
            moved.clear();
            Click(g, RandomMove(*g.State(), rng));
            if (moved.isEmpty())
                continue;
            for (const QVariant& point : moved[0][1].toList()) {
                const QPointF p = point.toPointF();
                arc = arc || p.x() < 0 || p.y() < 0 || p.x() > 5 || p.y() > 5;
            }
            // A capture's route is longer than a step's: it takes longer, within 1.6 s (twice as fast
            // when it waits, still longer than a step's 0.43 s: a 3/4 circle is 4.7 squares).
            if (arc)
                QVERIFY(moved[0][3].toInt() > 450 && moved[0][3].toInt() <= 1600);
        }
        QVERIFY(arc);
    }

    // A whole game by clicks: the record in the course's format, the settlement; replay only
    // after the game, forwards and by jumps, matching every position.
    void gameRecordReplay() {
        GameController g(dir_.path(), nullptr);
        QSignalSpy over(&g, &GameController::gameOver), notices(&g, &GameController::notice);
        g.startLocal(6, 30, 40);
        std::mt19937 rng(5);
        QStringList positions{Cells(g)};
        Click(g, RandomMove(*g.State(), rng));
        positions << Cells(g);
        QVERIFY(!g.startReplay());  // not during a game
        QCOMPARE(notices.count(), 1);
        while (g.playing()) {
            Click(g, RandomMove(*g.State(), rng));
            positions << Cells(g);
        }
        const int played = positions.size() - 1;
        QCOMPARE(over.count(), 1);
        const QString record = Record();
        QVERIFY(QRegularExpression("^([A-F][1-6]-[A-F][1-6] )+[SCRTI]#$").match(record).hasMatch());
        QCOMPARE(record.count('-'), played);
        QVERIFY(g.result().contains("Moves: " + QString::number(played)));
        QCOMPARE(QGuiApplication::clipboard()->text(), g.result());

        QVERIFY(g.startReplay());
        QCOMPARE(g.replayLength(), played);
        QCOMPARE(Cells(g), positions[0]);
        for (int k = 1; k <= played; k++) {
            g.replayGo(k);
            QCOMPARE(Cells(g), positions[k]);
        }
        for (int k : {played / 2, 0, played, played + 3}) {
            g.replayGo(k);
            QCOMPARE(Cells(g), positions[std::min(k, played)]);
        }
        g.clickSquare(0, 1);  // the replay's board does not play
        QCOMPARE(g.selected(), -1);
    }

    // A clock tick and a new message notify only themselves: QML does not read the board again,
    // and the message view keeps its place (rows are added, the model is not reset).
    void notifications() {
        GameController g(dir_.path(), nullptr);
        g.startLocal(6, 30, 40);
        QSignalSpy changed(&g, &GameController::changed), clock(&g, &GameController::clockChanged);
        QTest::qWait(1200);
        QCOMPARE(changed.count(), 0);
        QVERIFY(clock.count() >= 1);
        QSignalSpy inserted(g.messageModel(), &QAbstractItemModel::rowsInserted), reset(g.messageModel(), &QAbstractItemModel::modelReset);
        g.resign();
        QVERIFY(inserted.count() >= 4);  // the settlement's lines
        QCOMPARE(reset.count(), 0);
    }

    // A record does not say its board's size: replayed after a restart (no last game), an 8 x 8
    // record goes on an 8 x 8 board, a 6 x 6 one on 6 x 6.
    void replaySize() {
        {
            GameController g(dir_.path(), nullptr);
            g.startLocal(8, 30, 40);
            Click(g, SurakartaMove({7, 1}, {7, 2}, PieceColor::BLACK));  // H2-H3
            g.resign();
        }
        GameController fresh(dir_.path(), nullptr);
        QVERIFY(fresh.startReplay());
        QCOMPARE(fresh.boardSize(), 8);
        fresh.replayGo(1);
        QCOMPARE(fresh.State()->At({7, 2}), PieceColor::BLACK);
        {
            GameController g(dir_.path(), nullptr);
            g.startLocal(6, 30, 40);
            Click(g, SurakartaMove({0, 1}, {0, 2}, PieceColor::BLACK));
            g.resign();
        }
        GameController again(dir_.path(), nullptr);
        QVERIFY(again.startReplay());
        QCOMPARE(again.boardSize(), 6);
        QVERIFY(!again.flipped());

        GameController black(dir_.path(), nullptr);  // played as Black against the AI: replayed so too
        black.startLocal(6, 30, 40, "WHITE");
        QVERIFY(black.flipped());
        Click(black, SurakartaMove({0, 1}, {0, 2}, PieceColor::BLACK));
        black.resign();
        QVERIFY(black.startReplay());
        QVERIFY(black.flipped());
        black.leave();  // "New game", then "Replay": still that game's view
        QVERIFY(black.startReplay());
        QVERIFY(black.flipped());

        // The replay plays the record out, whatever no-capture limit the last local game had.
        GameController limit(dir_.path(), nullptr);
        limit.startLocal(6, 30, 1);
        limit.leave();
        QFile quiet(dir_.filePath("record/client/Team_7.txt"));
        QVERIFY(quiet.open(QIODevice::WriteOnly));
        quiet.write("A2-A3 A5-A4 B2-B3 B5-B4");
        quiet.close();
        QVERIFY(limit.startReplay());
        limit.replayGo(4);
        QCOMPARE(limit.State()->At({1, 3}), PieceColor::WHITE);  // B4
        QCOMPARE(limit.State()->At({1, 2}), PieceColor::BLACK);  // B3

        // An opponent's move far off the board, recorded as sent: replayed as an illegal move on
        // the board the others fit on, not a board too big to make.
        {
            QFile far(dir_.filePath("record/client/Team_7.txt"));
            QVERIFY(far.open(QIODevice::WriteOnly));
            far.write("A2-A3 A1-A99999 I#");
        }
        GameController faraway(dir_.path(), nullptr);
        QVERIFY(faraway.startReplay());
        QCOMPARE(faraway.boardSize(), 6);
        faraway.replayGo(2);
        QCOMPARE(faraway.replayStep(), 2);
        QCOMPARE(faraway.State()->At({0, 2}), PieceColor::BLACK);

        // An illegal last move (the AI's when it had none) is shown without an animation.
        QFile record(dir_.filePath("record/client/Team_7.txt"));
        QVERIFY(record.open(QIODevice::WriteOnly));
        record.write("A2-A3 A1-A1 I#");
        record.close();
        GameController illegal(dir_.path(), nullptr);
        QVERIFY(illegal.startReplay());
        QSignalSpy moved(&illegal, &GameController::moved);
        illegal.replayGo(1);
        QCOMPARE(moved.count(), 1);
        illegal.replayGo(2);
        QCOMPARE(illegal.replayStep(), 2);
        QCOMPARE(moved.count(), 1);
    }

    void resignAndTimeout() {
        GameController g(dir_.path(), nullptr);
        g.startLocal(6, 30, 40);
        Click(g, SurakartaMove({0, 1}, {0, 2}, PieceColor::BLACK));
        g.resign();  // White resigns
        QVERIFY(g.result().contains("RESIGN") && g.result().contains("Winner: BLACK") && g.result().contains("Moves: 1"));
        g.startLocal(6, 1, 40);
        QSignalSpy over(&g, &GameController::gameOver);
        QVERIFY(over.wait(3000));
        QVERIFY(g.result().contains("TIMEOUT") && g.result().contains("Winner: WHITE"));
        QCOMPARE(Record(), QString("T#"));
    }

    // The AI thinks on a worker thread and plays both sides locally; a result that comes after
    // the AI was turned off is dropped.
    void ai() {
        GameController g(dir_.path(), nullptr);
        g.startLocal(6, 30, 40);
        g.SetThinkTime(10);
        g.setAi(true);
        QTRY_VERIFY_WITH_TIMEOUT(g.State()->Info().num_round_ >= 5 || !g.playing(), 10000);
        g.setAi(false);
        QTRY_VERIFY(!g.thinking());
        const unsigned int round = g.State()->Info().num_round_;
        QTest::qWait(300);
        QCOMPARE(g.State()->Info().num_round_, round);

        g.startLocal(6, 30, 40);
        g.SetThinkTime(300);
        g.setAi(true);
        QVERIFY(g.thinking());
        g.clickSquare(0, 1);  // clicks are off while the AI plays
        QCOMPARE(g.selected(), -1);
        g.setAi(false);
        QVERIFY(g.thinking());  // its search runs on, but the board is ours again at once
        Click(g, SurakartaMove({0, 1}, {0, 2}, PieceColor::BLACK));
        QCOMPARE(g.State()->Info().num_round_, 2u);
        QTRY_VERIFY(!g.thinking());
        QCOMPARE(g.State()->Info().num_round_, 2u);  // the late move was dropped

        // "AI play" ends with its game: after "New game", a game between two players is theirs.
        g.startLocal(6, 30, 40);
        g.setAi(true);
        QVERIFY(g.aiOn());
        g.leave();
        QVERIFY(!g.aiOn());
        QTRY_VERIFY(!g.thinking());
        g.startLocal(6, 30, 40);
        QVERIFY(!g.aiOn());
        QTest::qWait(300);
        QCOMPARE(g.State()->Info().num_round_, 1u);  // nobody moved for Black
        g.setAi(true);
        g.startLocal(6, 30, 40);  // a new game straight away, too
        QVERIFY(!g.aiOn());

        // A new game while the AI still thinks about the last one: it moves in the new one.
        QVERIFY(g.startLocal(6, 30, 40, "BLACK").isEmpty());
        QVERIFY(g.thinking());
        g.resign();
        g.playAgain();
        QVERIFY(g.thinking());  // still the old search
        QTRY_COMPARE(g.State()->Info().num_round_, 2u);
    }

    // Against the AI: it answers our moves and only ours can be clicked; resigning is ours even
    // in its turn; with the AI as Black it opens the game; "Play again" keeps the opponent.
    void againstTheAi() {
        GameController g(dir_.path(), nullptr);
        g.SetThinkTime(10);
        QVERIFY(!g.startLocal(6, 30, 40, "RED").isEmpty());
        QVERIFY(g.startLocal(6, 30, 40, "WHITE").isEmpty());
        QVERIFY(g.flipped());  // we play Black: shown at the bottom
        QCOMPARE(g.status(), QString("Your move (BLACK)"));
        Click(g, SurakartaMove({0, 1}, {0, 2}, PieceColor::BLACK));
        QCOMPARE(g.State()->Info().num_round_, 2u);
        g.clickSquare(0, 4);  // White's piece: the AI's, not ours
        QCOMPARE(g.selected(), -1);
        QTRY_COMPARE(g.State()->Info().num_round_, 3u);  // the AI answered
        QCOMPARE(g.turn(), QString("BLACK"));
        g.resign();
        QVERIFY(g.result().contains("Winner: WHITE"));
        QVERIFY(g.startLocal(6, 30, 40, "BLACK").isEmpty());  // the AI opens
        QVERIFY(!g.flipped());                                // we play White, at the bottom already
        QTRY_COMPARE(g.State()->Info().num_round_, 2u);
        QCOMPARE(g.status(), QString("Your move (WHITE)"));
        g.resign();
        g.playAgain();
        QTRY_COMPARE(g.State()->Info().num_round_, 2u);  // the same opponent again

        // One second a move: the countdown starts after the last move's animation.
        GameController quick(dir_.path(), nullptr);
        QVERIFY(quick.startLocal(6, 1, 40, "WHITE").isEmpty());
        Click(quick, SurakartaMove({1, 1}, {2, 2}, PieceColor::BLACK));
        QTRY_COMPARE_WITH_TIMEOUT(quick.State()->Info().num_round_, 3u, 5000);
        QVERIFY(quick.playing());
        QCOMPARE(quick.timeLeft(), 1);  // ours, not yet running: the AI's move is still shown
    }

    // Online: the window's side by the AI against a session that plays random moves; the records
    // of the window and the server are the same. Then a rejection and a lost server.
    void online() {
        SurakartaServer server(SurakartaServer::Options{6, 40, 3000, false});
        QVERIFY(server.Listen(0, QHostAddress::LocalHost));
        QTemporaryDir other_dir;
        OnlineSession other(other_dir.path());
        std::mt19937 rng(8);
        connect(&other, &OnlineSession::started, &other, [&] {
            if (other.MyTurn())
                other.Play(RandomMove(*other.State(), rng));
        });
        connect(&other, &OnlineSession::moved, &other, [&](const SurakartaMove&, bool mine) {
            if (!mine && other.MyTurn())
                other.Play(RandomMove(*other.State(), rng));
        });
        GameController g(dir_.path(), nullptr);
        QSignalSpy over(&g, &GameController::gameOver);
        QVERIFY(g.startOnline("127.0.0.1", server.Port(), "A", "WHITE", "1").isEmpty());
        other.Connect("127.0.0.1", server.Port(), "B", "BLACK");
        QTRY_VERIFY(g.playing());
        QVERIFY(g.status() == "The opponent's move" || g.status() == "Your move (WHITE)");  // Black may have moved already
        g.SetThinkTime(20);
        g.setAi(true);
        QVERIFY(over.wait(20000));
        QCOMPARE(Record(), Read("record/server/Team_7.txt"));
        QVERIFY(g.messages().join('\n').contains("-> MOVE_OP"));

        GameController third(other_dir.path(), nullptr);
        QSignalSpy third_notices(&third, &GameController::notice);
        other.Ready();
        third.startOnline("127.0.0.1", server.Port(), "C", "BLACK", "1");  // the colour is taken
        QVERIFY(third_notices.wait(5000));
        QVERIFY(third_notices[0][0].toString().startsWith("The server rejected the game"));  // not a lost connection
        QCOMPARE(third.mode(), int(GameController::Idle));
    }

    // Closing the window during an online game sends LEAVE_OP before the connection goes.
    void leaveOnClose() {
        QFile::remove("log/server/Team_7.log");  // appended to: no line from an earlier run
        SurakartaServer server(SurakartaServer::Options{6, 40, 3000, false});
        QVERIFY(server.Listen(0, QHostAddress::LocalHost));
        auto g = std::make_unique<GameController>(dir_.path(), nullptr);
        g->startOnline("127.0.0.1", server.Port(), "A", "", "1");
        QTRY_VERIFY(g->messages().join('\n').contains("-> READY_OP"));
        g.reset();
        QTRY_VERIFY(Read("log/server/Team_7.log").contains("RECV 127.0.0.1 LEAVE_OP A"));
    }

    void serverGone() {
        auto server = std::make_unique<SurakartaServer>(SurakartaServer::Options{6, 40, 3000, false});
        QVERIFY(server->Listen(0, QHostAddress::LocalHost));
        GameController g(dir_.path(), nullptr);
        QSignalSpy notices(&g, &GameController::notice);
        g.startOnline("127.0.0.1", server->Port(), "A", "", "1");
        QTRY_VERIFY(g.messages().join('\n').contains("-> READY_OP"));
        server.reset();
        QVERIFY(notices.wait(3000));
        QCOMPARE(g.mode(), int(GameController::Idle));
    }
};

QTEST_MAIN(TestController)
#include "tst_controller.moc"
