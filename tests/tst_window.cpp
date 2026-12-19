// The window: settings and login checks, play, the record and replay, the settlement, chat,
// and the AI on its worker thread. Run with QT_QPA_PLATFORM=offscreen.
#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QTest>
#include <QTextEdit>
#include <QTimer>
#include <random>
#include "login.h"
#include "mainwindow.h"
#include "settings.h"
#include "surakartaboard.h"

namespace {

template <typename T>
T* Child(QWidget* w, const char* name) {
    T* child = w->findChild<T*>(name);
    if (!child)
        qFatal("no %s", name);
    return child;
}

void Click(QWidget* w, const char* button) { QTest::mouseClick(Child<QPushButton>(w, button), Qt::LeftButton); }

// The colours drawn on the window's board, row by row.
QString Drawn(MainWindow* window) {
    const SurakartaBoard* board = window->findChild<SurakartaBoard*>();
    const unsigned n = window->State().Size();
    QString s;
    for (unsigned y = 0; y < n; y++)
        for (unsigned x = 0; x < n; x++)
            s += QString::number(static_cast<int>((*board)[x][y]->GetColor()));
    return s;
}

QString Expected(const SurakartaState& state) {
    QString s;
    for (unsigned y = 0; y < state.Size(); y++)
        for (unsigned x = 0; x < state.Size(); x++)
            s += QString::number(static_cast<int>(state.At({x, y})));
    return s;
}

}  // namespace

class TestWindow : public QObject {
    Q_OBJECT
    QStringList boxes_;  // texts of the message boxes shown, answered OK or "No"
    QTimer closer_;

private slots:
    void initTestCase() {
        connect(&closer_, &QTimer::timeout, this, [this] {
            for (QWidget* w : QApplication::topLevelWidgets())
                if (auto* box = qobject_cast<QMessageBox*>(w); box && box->isVisible()) {
                    boxes_ << box->text();
                    if (QAbstractButton* no = box->button(QMessageBox::No))
                        no->click();
                    else
                        box->accept();
                }
        });
        closer_.start(10);
    }
    void init() { boxes_.clear(); }

    void settingsChecked() {
        Settings settings(6, 3, 40);
        QCOMPARE(Child<QLineEdit>(&settings, "BoardsizeEdit")->text(), QString("6"));
        QCOMPARE(Child<QLineEdit>(&settings, "CountdownEdit")->text(), QString("3"));
        for (const char* bad : {"0", "2", "5", "12", "x", ""}) {
            Child<QLineEdit>(&settings, "BoardsizeEdit")->setText(bad);
            Click(&settings, "Confirm");
            QCOMPARE(settings.result(), 0);
        }
        QCOMPARE(boxes_.size(), 6);
        Child<QLineEdit>(&settings, "BoardsizeEdit")->setText("8");
        Child<QLineEdit>(&settings, "CountdownEdit")->setText("0");
        Click(&settings, "Confirm");
        QCOMPARE(settings.result(), 0);
        Child<QLineEdit>(&settings, "CountdownEdit")->setText("5");
        Click(&settings, "Confirm");
        QCOMPARE(settings.result(), 1);
        QCOMPARE(settings.boardsize * 100 + settings.countdown, 805u);
    }

    void loginChecked() {
        Login login;
        auto fill = [&](QString user, QString color, QString room, QString port, QString ip) {
            Child<QLineEdit>(&login, "UsernameEdit")->setText(user);
            Child<QLineEdit>(&login, "PlayerEdit")->setText(color);
            Child<QLineEdit>(&login, "RoomEdit")->setText(room);
            Child<QLineEdit>(&login, "PortEdit")->setText(port);
            Child<QLineEdit>(&login, "IPEdit")->setText(ip);
        };
        const QStringList bad[] = {{"a b", "", "1", "10086", "127.0.0.1"}, {"A", "RED", "1", "10086", "127.0.0.1"},
                                   {"A", "", "256", "10086", "127.0.0.1"}, {"A", "", "1", "0", "127.0.0.1"},
                                   {"A", "", "1", "10086", ""}};
        for (const QStringList& b : bad) {
            fill(b[0], b[1], b[2], b[3], b[4]);
            Click(&login, "Confirm");
        }
        QCOMPARE(boxes_.size(), 5);
        fill("Team_7", "", "1", "1", "127.0.0.1");  // nothing listens on port 1: the window opens anyway
        Click(&login, "Confirm");
        MainWindow* online = nullptr;
        for (QWidget* w : QApplication::topLevelWidgets())
            if (auto* m = qobject_cast<MainWindow*>(w))
                online = m;
        QVERIFY(online);
        QCOMPARE(online->State().Size(), kDefaultBoardSize);  // the protocol's board
        delete online;
    }

    // A whole local game: the board drawn as the rules say after every move, the record file in
    // the course's format, the settlement, then the replay of the record forwards, back and by jumps.
    void playRecordReplay() {
        std::mt19937 rng(4);
        MainWindow w(6, 30, 40);
        QStringList positions{Drawn(&w)};
        while (!w.State().Info().IsEnd()) {
            const auto moves = w.State().LegalMoves();
            w.Move(moves[rng() % moves.size()]);
            QCOMPARE(Drawn(&w), Expected(w.State()));
            positions << Drawn(&w);
        }
        const qsizetype played = positions.size() - 1;
        w.gameOver(w.State().Info().end_reason_, w.State().Info().winner_);
        QFile file(GameRecord("client").FileName());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString record = QString::fromUtf8(file.readAll());
        QVERIFY(QRegularExpression("^([A-F][1-6]-[A-F][1-6] )+[SCRTI]#$").match(record).hasMatch());
        QCOMPARE(record.count('-'), played);

        QVERIFY(!boxes_.isEmpty());
        const QString settlement = boxes_.first();
        QVERIFY(settlement.contains(endReason2String(w.State().Info().end_reason_)));
        QVERIFY(settlement.contains("步数: " + QString::number(played) + "\n"));
        QCOMPARE(QGuiApplication::clipboard()->text(), settlement);
        QVERIFY(Child<QTextEdit>(&w, "receive_edit")->toPlainText().contains("Winner:"));

        for (qsizetype k = 1; k <= played; k++) {
            Click(&w, "next");
            QCOMPARE(Drawn(&w), positions[k]);
        }
        for (qsizetype k = played - 1; k >= 0; k--) {
            Click(&w, "back");
            QCOMPARE(Drawn(&w), positions[k]);
        }
        for (qsizetype k : {played / 2, played, qsizetype(0), played + 5}) {
            Child<QLineEdit>(&w, "lineEdit")->setText(QString::number(k));
            Click(&w, "jump");
            QCOMPARE(Drawn(&w), positions[std::min(k, played)]);
        }
    }

    void resignAndTimeout() {
        {
            MainWindow w(6, 30, 40);
            w.Move(w.State().LegalMoves().front());
            Click(&w, "resigne");  // White resigns
            QVERIFY(boxes_.value(0).contains("RESIGN") && boxes_.value(0).contains("Winner: BLACK"));
            QVERIFY(boxes_.value(0).contains("步数: 1\n"));
        }
        boxes_.clear();
        {
            MainWindow w(6, 1, 40);  // one second: Black runs out
            QTRY_VERIFY_WITH_TIMEOUT(!boxes_.isEmpty(), 4000);
            QVERIFY(boxes_[0].contains("TIMEOUT") && boxes_[0].contains("Winner: WHITE"));
            QFile file(GameRecord("client").FileName());
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(QString::fromUtf8(file.readAll()), QString("T#"));
        }
    }

    void serverMessages() {
        MainWindow w(6, 3, 40);
        w.SetNet(true);
        w.receiveMessage(NetworkData(OPCODE::READY_OP, "X", "BLACK", "1"));
        w.receiveMessage(NetworkData(OPCODE::END_OP, "", "1", "2"));  // stalemate, no winner
        QVERIFY(boxes_.value(0).contains("STALEMATE") && boxes_.value(0).contains("Winner: DRAW"));
        boxes_.clear();
        w.receiveMessage(NetworkData(OPCODE::REJECT_OP, "X", "color_taken", ""));
        QCOMPARE(boxes_.size(), 1);
        QVERIFY(boxes_[0].contains("color_taken"));
    }

    void chat() {
        MainWindow w(6, 30, 40);
        Child<QLineEdit>(&w, "send_edit")->setText("hello");
        Click(&w, "send_msg");  // offline
        w.SetNet(true);
        for (const char* text : {"hello world", "你好"}) {
            Child<QLineEdit>(&w, "send_edit")->setText(text);
            Click(&w, "send_msg");
        }
        QCOMPARE(boxes_.size(), 3);
        Child<QLineEdit>(&w, "send_edit")->setText("hello");
        Click(&w, "send_msg");
        QCOMPARE(boxes_.size(), 3);
        QVERIFY(Child<QTextEdit>(&w, "receive_edit")->toPlainText().contains("hello"));
    }

    // The AI thinks on a worker thread: the window keeps running, a result that comes after a move
    // by hand is dropped, and online it answers the opponent's moves.
    void aiOnWorkerThread() {
        MainWindow w(6, 3, 40);
        w.SetNet(true);
        w.SetThinkTime(300);
        Click(&w, "ai");
        w.receiveMessage(NetworkData(OPCODE::READY_OP, "X", "BLACK", "1"));  // Black: the AI starts
        QVERIFY(w.Thinking());
        QElapsedTimer t;
        t.start();
        QCoreApplication::processEvents();
        QVERIFY(t.elapsed() < 100);
        w.Move(w.State().LegalMoves().front());  // a move by hand first
        QTRY_VERIFY(!w.Thinking());
        QCOMPARE(w.State().Info().num_round_, 2u);  // the late result was dropped
        w.SetThinkTime(20);
        const SurakartaMove reply = w.State().LegalMoves().front();
        w.receiveMessage(NetworkData(OPCODE::MOVE_OP, PositionToString(reply.from), PositionToString(reply.to), ""));
        QTRY_VERIFY(!w.Thinking());
        QCOMPARE(w.State().Info().num_round_, 4u);  // the AI answered
        QVERIFY(!w.State().Info().IsEnd());
    }

    void windowsIndependent() {
        std::mt19937 rng(6);
        MainWindow a(8, 30, 40), b(6, 30, 40), c(10, 30, 40);
        for (int k = 0; k < 20; k++)
            for (MainWindow* w : {&a, &b, &c}) {
                if (w->State().Info().IsEnd())
                    continue;
                const auto moves = w->State().LegalMoves();
                w->Move(moves[rng() % moves.size()]);
                QCOMPARE(Drawn(w), Expected(w->State()));
            }
        QCOMPARE(a.State().Size() * 100 + b.State().Size() * 10 + c.State().Size() % 10, 860u);
    }
};

QTEST_MAIN(TestWindow)
#include "tst_window.moc"
