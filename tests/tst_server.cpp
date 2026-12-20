// Server_Team_7's referee, in process, driven by scripted clients over TCP (the course protocol).
#include <QFile>
#include <QSignalSpy>
#include <QTest>
#include <deque>
#include <memory>
#include <random>
#include "NetworkLibrary/networksocket.h"
#include "surakartacommon.h"
#include "surakartaserver.h"

namespace {

QString N(auto value) {
    return QString::number(static_cast<int>(value));
}

struct Client {
    std::unique_ptr<NetworkSocket> socket = std::make_unique<NetworkSocket>(new QTcpSocket);  // which it owns
    QTcpSocket* tcp = socket->base();
    std::deque<NetworkData> inbox;

    explicit Client(quint16 port) {
        QObject::connect(socket.get(), &NetworkSocket::receive, [this](const NetworkData& d) { inbox.push_back(d); });
        socket->hello("127.0.0.1", port);
        tcp->waitForConnected(2000);
    }
    void Send(OPCODE op, const QString& a = "", const QString& b = "", const QString& c = "") { socket->send(NetworkData(op, a, b, c)); }
    /// The next message, waiting up to `ms`; if none came, LEAVE_OP (which a server never sends).
    NetworkData Next(int ms = 2000) {
        (void)QTest::qWaitFor([this] { return !inbox.empty(); }, ms);
        if (inbox.empty())
            return NetworkData(OPCODE::LEAVE_OP, "", "", "");
        NetworkData d = inbox.front();
        inbox.pop_front();
        return d;
    }
    void Ready(const QString& name, const QString& color) { Send(OPCODE::READY_OP, name, color, "1"); }
};

QString Read(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

QString Record() {
    QFile f("record/server/Team_7.txt");
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

}  // namespace

class TestServer : public QObject {
    Q_OBJECT
    std::unique_ptr<SurakartaServer> server_;
    quint16 port_ = 0;

    /// Two clients, A Black and B White, with the game started.
    std::pair<std::unique_ptr<Client>, std::unique_ptr<Client>> Game() {
        auto a = std::make_unique<Client>(port_), b = std::make_unique<Client>(port_);
        a->Ready("A", "BLACK");
        b->Ready("B", "WHITE");
        a->Next();
        b->Next();
        return {std::move(a), std::move(b)};
    }

    /// A fresh server; the 3 s clock is the protocol's, short ones are for the timeout test.
    void Start(int timeout_ms = 3000, bool quit_when_empty = false) {
        server_ = std::make_unique<SurakartaServer>(SurakartaServer::Options{6, 40, timeout_ms, quit_when_empty});
        QVERIFY(server_->Listen(0, QHostAddress::LocalHost));
        port_ = server_->Port();
    }

   private slots:
    void init() { Start(); }
    void cleanup() { server_.reset(); }

    void rejections() {
        Client a(port_), b(port_);
        for (auto [name, color, room] : {std::tuple{"bad name", "BLACK", "1"}, {"A", "RED", "1"}, {"A", "BLACK", "256"}}) {
            a.Send(OPCODE::READY_OP, name, color, room);
            QCOMPARE(a.Next().op, OPCODE::REJECT_OP);
        }
        a.Ready("A", "BLACK");
        a.Ready("A", "BLACK");  // refused, so the first has arrived: B's below must come after it
        QCOMPARE(a.Next().data2, QString("already_ready"));
        b.Ready("B", "BLACK");  // the colour is taken
        const NetworkData d = b.Next();
        QCOMPARE(d.op, OPCODE::REJECT_OP);
        QCOMPARE(d.data1, QString("B"));
        b.Ready("B", "");  // an empty colour: the other one
        const NetworkData ra = a.Next(), rb = b.Next();
        QCOMPARE(ra.data1 + ra.data2 + rb.data1 + rb.data2, QString("BBLACKAWHITE"));
        Client c(port_);
        c.Ready("C", "");  // a game is on
        QCOMPARE(c.Next().op, OPCODE::REJECT_OP);
    }

    // A ready player whose connection closes as the other's READY arrives is no opponent: the
    // other keeps waiting instead of getting a game that ends at once.
    void readyPeerGone() {
        int games = 0;
        for (int k = 0; k < 5; k++) {
            Client a(port_), b(port_);
            a.Ready("A", "BLACK");
            a.Ready("A", "BLACK");  // refused: the first has arrived, A is ready
            QCOMPARE(a.Next().data2, QString("already_ready"));
            a.tcp->abort();  // gone, and B ready in the same breath
            b.Ready("B", "WHITE");
            b.tcp->flush();
            games += b.Next(300).op == OPCODE::READY_OP;
        }
        QCOMPARE(games, 0);
    }

    // Nor is it paired when the game starts: with A gone, B and C ready play each other.
    void readyPeerGoneThreeClients() {
        for (int k = 0; k < 5; k++) {
            QTest::qWait(100);  // the last round's clients gone and the game over
            Client a(port_), b(port_), c(port_);
            a.Ready("A", "BLACK");
            a.Ready("A", "BLACK");  // refused: the first has arrived, A is ready
            QCOMPARE(a.Next().data2, QString("already_ready"));
            a.tcp->abort();
            b.Ready("B", "WHITE");
            c.Ready("C", "BLACK");
            b.tcp->flush();
            c.tcp->flush();
            QCOMPARE(b.Next().data1, QString("C"));  // READY_OP naming the opponent
            QCOMPARE(c.Next().data1, QString("B"));
        }
    }

    // READY_OP behind LEAVE_OP in one write: the connection is closing as READY_OP is read. That
    // player is no one to start a game with (StartGame() would find one ready player, not two).
    void readyAfterLeave() {
        Client a(port_), b(port_);
        a.Ready("A", "BLACK");
        a.Ready("A", "BLACK");  // refused: the first has arrived, A is ready
        QCOMPARE(a.Next().data2, QString("already_ready"));
        b.tcp->write(NetworkData(OPCODE::LEAVE_OP, "B", "", "").encode() + NetworkData(OPCODE::READY_OP, "B", "WHITE", "1").encode());
        b.tcp->flush();
        QCOMPARE(a.Next(500).op, OPCODE::LEAVE_OP);  // nothing: no game
        // And the server is still there for the next one.
        Client c(port_);
        c.Ready("C", "WHITE");
        QCOMPARE(a.Next().data1, QString("C"));
    }

    void illegalAndOutOfTurn() {
        {
            auto [a, b] = Game();
            a->Send(OPCODE::MOVE_OP, "A02", "A4");  // not a neighbour (A02 is A2)
            NetworkData d = b->Next();
            QCOMPARE(d.op, OPCODE::MOVE_OP);
            QCOMPARE(d.data3, QString("998244353"));  // END_OP follows
            d = b->Next();
            QCOMPARE(d.op, OPCODE::END_OP);
            QCOMPARE(d.data1 + " " + d.data2 + " " + d.data3,
                     N(SurakartaIllegalMoveReason::ILLIGAL_NON_CAPTURE_MOVE) + " " + N(SurakartaEndReason::ILLIGAL_MOVE) + " 1");
            QCOMPARE(a->Next().op, OPCODE::END_OP);
            QCOMPARE(Record(), QString("A2-A4 I#"));  // squares in the standard form
        }
        {
            auto [a, b] = Game();
            b->Send(OPCODE::MOVE_OP, "A5", "A4");  // White first: White loses
            a->Next();
            const NetworkData d = a->Next();
            QCOMPARE(d.data1, N(SurakartaIllegalMoveReason::NOT_PLAYER_TURN));
            QCOMPARE(d.data3, QString("0"));
        }
        {
            auto [a, b] = Game();
            a->Send(OPCODE::MOVE_OP, "", "Z99");  // garbage: off the board, not a crash
            b->Next();
            QCOMPARE(b->Next().data1, N(SurakartaIllegalMoveReason::OUT_OF_BOARD));
            QCOMPARE(Record(), QString("?-Z99 I#"));  // "" is no square; Z99 one, if far off
        }
    }

    // The log names a client that left by its address, read when it came (it is gone after).
    void leaveLogged() {
        const auto lines = [] { return Read("log/server/Team_7.log").count("disconnected"); };
        const auto before = lines();  // the log is appended to
        {
            Client a(port_);
        }
        QTRY_COMPARE(lines(), before + 1);
        const QString log = Read("log/server/Team_7.log");
        const QString last = log.mid(log.lastIndexOf("disconnected"));
        QVERIFY2(last.startsWith("disconnected 127.0.0.1"), qPrintable(last.left(60)));
    }

    void resignTimeoutLeave() {
        {
            auto [a, b] = Game();
            b->Send(OPCODE::RESIGN_OP);  // not White's turn: ignored
            QCOMPARE(a->Next(300).op, OPCODE::LEAVE_OP);
            a->Send(OPCODE::RESIGN_OP);
            const NetworkData d = b->Next();
            QCOMPARE(d.data2 + d.data3, N(SurakartaEndReason::RESIGN) + "1");
            QCOMPARE(Record(), QString("R#"));
        }
        {
            Start(500);
            auto [a, b] = Game();
            QElapsedTimer t;  // started before the server starts White's clock
            t.start();
            a->Send(OPCODE::MOVE_OP, "A2", "A3");
            b->Next();
            const NetworkData d = a->Next(2000);  // White does not answer within 0.5 s
            QCOMPARE(d.data2 + d.data3, N(SurakartaEndReason::TIMEOUT) + "0");
            QVERIFY2(t.elapsed() >= 500, qPrintable(QString::number(t.elapsed())));  // never early
            QCOMPARE(Record(), QString("A2-A3 T#"));
        }
        {
            auto [a, b] = Game();
            b->Send(OPCODE::LEAVE_OP, "B");  // leaving during a game is resigning
            const NetworkData d = a->Next();
            QCOMPARE(d.data2 + d.data3, N(SurakartaEndReason::RESIGN) + "0");
        }
    }

    // TCP may cut a message in two: both the server and the client socket wait for the rest.
    void splitMessages() {
        QTcpSocket raw;
        raw.connectToHost("127.0.0.1", port_);
        QVERIFY(raw.waitForConnected(2000));
        Client b(port_);
        b.Ready("B", "WHITE");
        NetworkData ready(OPCODE::READY_OP, "A", "BLACK", "1");
        const QByteArray message = ready.encode();
        raw.write(message.left(10));
        raw.flush();
        QTest::qWait(200);
        raw.write(message.mid(10));
        raw.flush();
        QCOMPARE(b.Next().data1, QString("A"));  // the game started: the server read A's READY_OP

        QTcpServer listener;
        QVERIFY(listener.listen(QHostAddress::LocalHost));
        Client c(listener.serverPort());
        QVERIFY(listener.waitForNewConnection(2000));
        QTcpSocket* peer = listener.nextPendingConnection();
        NetworkData move(OPCODE::MOVE_OP, "A2", "A3", "");
        const QByteArray bytes = move.encode();
        peer->write(bytes.left(7));
        peer->flush();
        QTest::qWait(200);
        peer->write(bytes.mid(7));
        peer->flush();
        QCOMPARE(c.Next().data2, QString("A3"));
    }

    // Whole games of random legal moves: forwarded as sent, END_OP as the rules say, the record as
    // the clients would write it; then READY_OP again for the next game on the same connections.
    void games() {
        std::mt19937 rng(9);
        auto [a, b] = Game();
        for (int g = 0; g < 5; g++) {
            if (g) {
                a->Ready("A", "BLACK");
                b->Ready("B", "WHITE");
                a->Next();
                b->Next();
            }
            SurakartaState s(6, 40);
            QString record;
            Client* side[2] = {a.get(), b.get()};
            while (true) {
                const auto moves = s.LegalMoves();
                SurakartaMove m = moves[rng() % moves.size()];
                for (const auto& x : moves)
                    if (s.At(x.to) != PieceColor::NONE && rng() % 2) {
                        m = x;
                        break;
                    }
                Client* me = side[int(s.Info().current_player_)];
                Client* other = side[1 - int(s.Info().current_player_)];
                me->Send(OPCODE::MOVE_OP, PositionToString(m.from), PositionToString(m.to));
                record += PositionToString(m.from) + "-" + PositionToString(m.to) + " ";
                const auto r = s.Move(m);
                const NetworkData d = other->Next();
                QCOMPARE(d.data1 + d.data2, PositionToString(m.from) + PositionToString(m.to));
                if (!r.IsEnd())
                    continue;
                const NetworkData end = a->Next();
                b->Next();
                QCOMPARE(end.data2 + end.data3, N(r.end_reason_) + N(r.winner_));
                QCOMPARE(Record(), record + QChar(EndReasonLetter(r.end_reason_)) + "#");
                break;
            }
        }
    }

    void quitsWhenEveryoneLeft() {
        Start(3000, true);
        QSignalSpy finished(server_.get(), &SurakartaServer::finished);
        {
            auto [a, b] = Game();
            a->Send(OPCODE::RESIGN_OP);
            a->Next();
            b->Next();
        }
        QVERIFY(finished.wait(2000));
    }
};

QTEST_GUILESS_MAIN(TestServer)
#include "tst_server.moc"
