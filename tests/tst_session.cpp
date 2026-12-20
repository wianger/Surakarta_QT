// OnlineSession, the client side of the protocol, against the referee in process.
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <memory>
#include <random>
#include "NetworkLibrary/networkserver.h"
#include "onlinesession.h"
#include "surakartacommon.h"
#include "surakartaserver.h"

namespace {

QString Read(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

// A random legal move, a capture half of the time when there is one (so games end).
SurakartaMove RandomMove(const SurakartaState& s, std::mt19937& rng) {
    const auto moves = s.LegalMoves();
    for (const auto& m : moves)
        if (s.At(m.to) != PieceColor::NONE && rng() % 2)
            return m;
    return moves[rng() % moves.size()];
}

}  // namespace

class TestSession : public QObject {
    Q_OBJECT
    std::unique_ptr<SurakartaServer> server_;
    QTemporaryDir dir_;
    std::unique_ptr<OnlineSession> black_, white_;

    /// Two sessions in their own folders, connected and ready, the game started.
    void Start(int timeout_ms = 3000) {
        server_ = std::make_unique<SurakartaServer>(SurakartaServer::Options{6, 40, timeout_ms, false});
        QVERIFY(server_->Listen(0, QHostAddress::LocalHost));
        for (const char* sub : {"b", "w"})
            QDir(dir_.path()).mkpath(sub);
        black_ = std::make_unique<OnlineSession>(dir_.filePath("b"));
        white_ = std::make_unique<OnlineSession>(dir_.filePath("w"));
        QSignalSpy b(black_.get(), &OnlineSession::started), w(white_.get(), &OnlineSession::started);
        black_->Connect("127.0.0.1", server_->Port(), "A", "BLACK");
        white_->Connect("127.0.0.1", server_->Port(), "B", "");
        QVERIFY(b.wait(5000) || b.count());
        QVERIFY(w.count() || w.wait(5000));
    }

   private slots:
    void cleanup() {
        black_.reset();
        white_.reset();
        server_.reset();
    }

    // Whole games: each move reaches the other side, both end with the server's verdict, and the
    // three records are the same; then another game on the same connections.
    void games() {
        Start();
        QCOMPARE(black_->Side(), PieceColor::BLACK);
        QCOMPARE(white_->Side(), PieceColor::WHITE);  // assigned by the server
        QCOMPARE(white_->Opponent(), QString("A"));
        std::mt19937 rng(11);
        for (int g = 0; g < 3; g++) {
            if (g) {
                QSignalSpy started(white_.get(), &OnlineSession::started);
                black_->Ready();
                white_->Ready();
                QVERIFY(started.wait(5000));
                QTRY_VERIFY(black_->InGame());
            }
            QSignalSpy ended(white_.get(), &OnlineSession::ended), black_ended(black_.get(), &OnlineSession::ended);
            while (ended.isEmpty()) {
                OnlineSession* me = black_->MyTurn() ? black_.get() : white_.get();
                OnlineSession* other = me == black_.get() ? white_.get() : black_.get();
                QVERIFY(me->MyTurn() && !other->MyTurn());
                QSignalSpy moved(other, &OnlineSession::moved);
                QVERIFY(me->Play(RandomMove(*me->State(), rng)));
                QVERIFY(moved.wait(5000));
                QCOMPARE(Expected(*other->State()), Expected(*me->State()));
                if (me->State()->Info().IsEnd())
                    QVERIFY(ended.wait(5000) || !ended.isEmpty());
            }
            QTRY_VERIFY(!black_ended.isEmpty());  // both have the verdict, and so their whole records
            QCOMPARE(white_->State()->Info().end_reason_, black_->State()->Info().end_reason_);
            const QString record = Read("record/server/Team_7.txt");
            QVERIFY(record.endsWith('#'));
            QCOMPARE(Read(black_->RecordFile()), record);
            QCOMPARE(Read(white_->RecordFile()), record);
            QCOMPARE(RecordMoves(record).size(), std::size_t(black_->State()->MovesPlayed()));
        }
    }

    // An illegal move is not played on either side: no move to show, the server's verdict next.
    void illegalMove() {
        Start();
        QSignalSpy black_moved(black_.get(), &OnlineSession::moved), white_moved(white_.get(), &OnlineSession::moved);
        QSignalSpy ended(white_.get(), &OnlineSession::ended);
        QVERIFY(black_->Play(SurakartaMove({0, 0}, {0, 0}, PieceColor::BLACK)));  // A1-A1
        QVERIFY(ended.wait(5000));
        QCOMPARE(ended[0][0].value<SurakartaEndReason>(), SurakartaEndReason::ILLIGAL_MOVE);
        QCOMPARE(black_moved.count(), 0);
        QCOMPARE(white_moved.count(), 0);
    }

    // END_OP is taken only to end the game being played: one with no result in it does not make
    // a record "?#", and one after the game is over is ignored.
    void badEndings() {
        NetworkServer fake;  // a server that says what the test wants
        QVERIFY(fake.listen(QHostAddress::LocalHost));
        QTcpSocket* peer = nullptr;
        connect(&fake, &NetworkServer::receive, this, [&](QTcpSocket* client, const NetworkData& d) {
            if (d.op == OPCODE::READY_OP)
                peer = client;
        });
        QDir(dir_.path()).mkpath("bad");
        OnlineSession session(dir_.filePath("bad"));
        QSignalSpy started(&session, &OnlineSession::started), ended(&session, &OnlineSession::ended);
        session.Connect("127.0.0.1", fake.serverPort(), "A", "BLACK");
        QTRY_VERIFY(peer);
        fake.send(peer, NetworkData(OPCODE::READY_OP, "B", "BLACK", "1"));
        QVERIFY(started.wait(5000));
        fake.send(peer, NetworkData(OPCODE::END_OP, "", "", ""));  // no result
        QVERIFY(ended.wait(5000));
        QCOMPARE(ended[0][0].value<SurakartaEndReason>(), SurakartaEndReason::ILLIGAL_MOVE);  // the other side's fault
        QCOMPARE(ended[0][1].value<SurakartaPlayer>(), PieceColor::BLACK);
        QCOMPARE(Read(session.RecordFile()), QString("I#"));
        fake.send(peer, NetworkData(OPCODE::END_OP, "", "4", "1"));  // the game is over already
        QTest::qWait(300);
        QCOMPARE(ended.count(), 1);
        QCOMPARE(session.State()->Info().end_reason_, SurakartaEndReason::ILLIGAL_MOVE);
        session.Leave();
    }

    void notMyTurn() {
        Start();
        QVERIFY(!white_->Play(white_->State()->LegalMoves().empty() ? SurakartaMove() : SurakartaMove({0, 4}, {0, 3}, PieceColor::WHITE)));
        QVERIFY(black_->MyTurn());
    }

    void resignAndTimeout() {
        Start(500);
        QSignalSpy ended(white_.get(), &OnlineSession::ended);
        QVERIFY(ended.wait(5000));  // Black does not move within 0.5 s
        QCOMPARE(ended[0][0].value<SurakartaEndReason>(), SurakartaEndReason::TIMEOUT);
        QCOMPARE(Read(white_->RecordFile()), QString("T#"));  // a record even without a move
        QSignalSpy again(white_.get(), &OnlineSession::started);
        black_->Ready();
        white_->Ready();
        QVERIFY(again.wait(5000));
        QSignalSpy ended2(black_.get(), &OnlineSession::ended);
        black_->Resign();
        QVERIFY(ended2.wait(5000));
        QCOMPARE(ended2[0][1].value<SurakartaPlayer>(), PieceColor::WHITE);
    }

    void rejectedAndFailed() {
        Start();
        OnlineSession third(dir_.filePath("b"));
        QSignalSpy rejected(&third, &OnlineSession::rejected);
        third.Connect("127.0.0.1", server_->Port(), "C", "");
        QVERIFY(rejected.wait(5000));  // a game is on

        QSignalSpy lost(black_.get(), &OnlineSession::failed);
        server_.reset();  // the server goes away mid-game
        QVERIFY(lost.wait(5000));
        QVERIFY(!black_->InGame());

        quint16 closed = 0;
        {
            QTcpServer probe;  // a free port, closed again: nothing listens there
            QVERIFY(probe.listen(QHostAddress::LocalHost));
            closed = probe.serverPort();
        }
        OnlineSession nobody(dir_.filePath("b"));
        QSignalSpy failed(&nobody, &OnlineSession::failed);
        nobody.Connect("127.0.0.1", closed, "D", "");
        QVERIFY(failed.wait(10000));  // Windows retries a refused connection for about 2 s
    }

    void leaveIsQuiet() {
        Start();
        QSignalSpy failed(black_.get(), &OnlineSession::failed);
        black_->Leave();
        QTest::qWait(300);
        QCOMPARE(failed.count(), 0);
    }

   public:
    static QString Expected(const SurakartaState& s) {
        QString text;
        for (unsigned y = 0; y < s.Size(); y++)
            for (unsigned x = 0; x < s.Size(); x++)
                text += QString::number(static_cast<int>(s.At({x, y})));
        return text;
    }
};

QTEST_GUILESS_MAIN(TestSession)
#include "tst_session.moc"
