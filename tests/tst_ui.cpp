// The QML window itself: it loads, the start panel starts a game, the board takes clicks where
// its squares are drawn and scales with the window.
#include <QElapsedTimer>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/QQmlExtensionPlugin>
#include "gamecontroller.h"

Q_IMPORT_QML_PLUGIN(SurakartaPlugin)

class TestUi : public QObject {
    Q_OBJECT
    std::unique_ptr<QQmlApplicationEngine> engine_;
    QQuickWindow* window_ = nullptr;
    GameController* game_ = nullptr;

    QQuickItem* Item(const char* name) const { return window_->findChild<QQuickItem*>(name); }
    void ClickItem(const char* name) {
        QQuickItem* item = Item(name);
        QVERIFY2(item, name);
        QTest::mouseClick(window_, Qt::LeftButton, {}, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
    }
    QPoint Square(int x, int y) const {
        QQuickItem* board = Item("board");
        const qreal unit = board->property("unit").toReal();
        if (game_->flipped()) {  // drawn half a turn round
            x = game_->boardSize() - 1 - x;
            y = game_->boardSize() - 1 - y;
        }
        const QPointF p(board->property("ox").toReal() + x * unit, board->property("oy").toReal() + y * unit);
        return board->mapToScene(p).toPoint();
    }

   private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Fusion");
        engine_ = std::make_unique<QQmlApplicationEngine>();
        QStringList warnings;
        connect(engine_.get(), &QQmlApplicationEngine::warnings, this, [&](const QList<QQmlError>& list) {
            for (const QQmlError& e : list)
                warnings << e.toString();
        });
        engine_->loadFromModule("Surakarta", "Main");
        QCOMPARE(engine_->rootObjects().size(), 1);
        window_ = qobject_cast<QQuickWindow*>(engine_->rootObjects().first());
        QVERIFY(window_);
        QVERIFY(QTest::qWaitForWindowExposed(window_));
        game_ = window_->findChild<GameController*>("game");
        QVERIFY(game_);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }

    void cleanupTestCase() {  // the window, then what it left to be deleted, while the application lives
        engine_.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    void startAndPlay() {
        QVERIFY(Item("start")->isVisible());
        ClickItem("startButton");  // a local game with the defaults
        QCOMPARE(game_->mode(), int(GameController::Local));
        QTRY_VERIFY(!Item("start")->isVisible());
        QTRY_VERIFY(Item("messages")->property("count").toInt() >= 1);  // "Local game, ..." is shown
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QCOMPARE(game_->selected(), 1 * 6 + 0);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        QCOMPARE(game_->State()->Info().num_round_, 2u);
        QCOMPARE(game_->turn(), QString("WHITE"));
    }

    // Against the AI playing White we play Black: our pieces at the bottom, and clicks still find
    // the squares where they are drawn.
    void ourSideBelow() {
        game_->startLocal(6, 30, 40, "WHITE");
        QVERIFY(game_->flipped());
        const QPoint black = Square(0, 1), white = Square(0, 4);
        QVERIFY(black.y() > white.y());  // Black below White
        QTest::mouseClick(window_, Qt::LeftButton, {}, black);
        QCOMPARE(game_->selected(), 1 * 6 + 0);
        game_->leave();
    }

    // The replay's controls stay inside the window: Back, Next and a slider to any move.
    void replayControls() {
        game_->startLocal(6, 30, 40);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        game_->resign();
        QTest::keyClick(window_, Qt::Key_Escape);  // the settlement's dialog
        QVERIFY(game_->startReplay());
        for (const char* name : {"back", "next", "replaySlider"}) {
            QQuickItem* item = Item(name);
            QVERIFY2(item && item->isVisible(), name);
            const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
            QVERIFY2(r.right() <= window_->width() && r.bottom() <= window_->height(), name);
        }
        ClickItem("next");
        QCOMPARE(game_->replayStep(), 1);
        QVERIFY(Item("board")->property("animating").toBool());
        ClickItem("back");  // the board is set back at once, with no piece still travelling
        QCOMPARE(game_->replayStep(), 0);
        QVERIFY(!Item("board")->property("animating").toBool());
        QCOMPARE(Item("board")->property("movingTo").toInt(), -1);
        game_->leave();
    }

    // A move played while another is animated waits for it: shown in turn, never cut short, twice
    // as fast; until it is shown the board takes no clicks.
    void movesQueue() {
        game_->startLocal(6, 30, 40);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));  // A2-A3
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 4));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 3));  // A5-A4, during A2-A3's animation
        QCOMPARE(game_->State()->Info().num_round_, 3u);
        QQuickItem* board = Item("board");
        QCOMPARE(board->property("queue").toList().size(), 1);
        QCOMPARE(board->property("movingTo").toInt(), 2 * 6 + 0);  // still A3
        QCOMPARE(board->property("movingPiece").toInt(), int(PieceColor::BLACK));
        const QVariantMap waiting = board->property("waiting").toMap();  // A5-A4 not shown yet
        QCOMPARE(waiting.value(QString::number(4 * 6)).toInt(), int(PieceColor::WHITE));
        QCOMPARE(waiting.value(QString::number(3 * 6)).toInt(), -1);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(1, 1));  // Black's turn, but not shown yet
        QCOMPARE(game_->selected(), -1);
        QTRY_COMPARE(board->property("movingTo").toInt(), 3 * 6 + 0);  // then A4's turn, faster
        QCOMPARE(board->property("movingPiece").toInt(), int(PieceColor::WHITE));
        QVERIFY(board->property("queue").toList().isEmpty());
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(1, 1));  // shown now: B2 can be chosen
        QCOMPARE(game_->selected(), 1 * 6 + 1);
        QTRY_VERIFY(!board->property("animating").toBool());
        game_->leave();
    }

    // A game that ended during its last move's animation, then left: its settlement does not open
    // later over the start panel or the next game.
    void resultDroppedWithTheGame() {
        game_->startLocal(6, 30, 1);  // the first move ends the game
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        QVERIFY(!game_->playing());
        QVERIFY(Item("board")->property("animating").toBool());
        game_->leave();
        QVERIFY(!Item("board")->property("animating").toBool());
        game_->startLocal(6, 30, 40);  // the next game's first move arrives: still no settlement
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        QTRY_VERIFY(!Item("board")->property("animating").toBool());
        QVERIFY(!window_->findChild<QObject*>("result")->property("opened").toBool());
        game_->leave();
    }

    // The settlement opens once the last move's animation has arrived, not during it.
    void resultAfterAnimation() {
        game_->startLocal(6, 30, 1);  // a no-capture limit of 1: the first move ends the game
        QObject* result = window_->findChild<QObject*>("result");
        QVERIFY(result);
        QElapsedTimer t;
        t.start();
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        QVERIFY(!game_->playing());
        QVERIFY(!result->property("opened").toBool());
        QTRY_VERIFY(result->property("opened").toBool());
        QVERIFY(t.elapsed() >= 300);  // a step's animation takes at least 350 ms
        QTest::keyClick(window_, Qt::Key_Escape);
        game_->leave();
    }

    void scales() {
        game_->startLocal(6, 30, 40);
        const qreal before = Item("board")->property("unit").toReal();
        window_->resize(window_->width() + 300, window_->height() + 300);
        QTRY_VERIFY(Item("board")->property("unit").toReal() > before);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(1, 1));  // Black's piece, where it is now drawn
        QCOMPARE(game_->selected(), 1 * 6 + 1);
    }
};

QTEST_MAIN(TestUi)
#include "tst_ui.moc"
