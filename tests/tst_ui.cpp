// The QML window itself: it loads, the start panel starts a game, the board takes clicks where
// its squares are drawn and scales with the window.
#include <QtQuickTest/quicktest.h>
#include <QElapsedTimer>
#include <QFont>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStringListModel>
#include <QTest>
#include <QtQml/QQmlExtensionPlugin>
#include <algorithm>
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
    /// Waits for the settlement and closes it, so that it does not stand over the next test's clicks.
    void CloseResult() {
        QObject* result = window_->findChild<QObject*>("result");
        QVERIFY(result);
        QTRY_VERIFY(result->property("opened").toBool());
        QTest::keyClick(window_, Qt::Key_Escape);
        QTRY_VERIFY(!result->property("opened").toBool());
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
        QStringList warnings;  // while loading; later warnings fail their test (init())
        const auto loading = connect(engine_.get(), &QQmlApplicationEngine::warnings, this, [&](const QList<QQmlError>& list) {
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
        disconnect(loading);  // `warnings` ends here
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }

    // A QML warning (a failed binding, a TypeError) fails the test it happens in.
    void init() { QTest::failOnWarning(QRegularExpression(R"(\.qml:\d+)")); }

    void cleanupTestCase() {  // the window, then what it left to be deleted, while the application lives
        engine_.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    // At the smallest window the start panel stays over the board's place, clear of the messages.
    void startPanelBesideMessages() {
        const QSize before = window_->size();
        window_->resize(window_->minimumSize());
        QTRY_COMPARE(window_->size(), window_->minimumSize());
        QTRY_VERIFY(window_->contentItem()->width() == window_->minimumWidth());
        QQuickItem *panel = Item("start"), *messages = Item("messages");
        const QRectF p = panel->mapRectToScene(QRectF(0, 0, panel->width(), panel->height()));
        const QRectF m = messages->mapRectToScene(QRectF(0, 0, messages->width(), messages->height()));
        QVERIFY2(p.right() < m.left(), qPrintable(QString("panel %1..%2, messages from %3").arg(p.left()).arg(p.right()).arg(m.left())));
        QVERIFY(p.left() >= 0 && p.bottom() <= window_->height());
        window_->resize(before);
        QTRY_COMPARE(window_->size(), before);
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
        QQuickItem *black = nullptr, *white = nullptr;  // where the board draws A2 and A5
        for (QQuickItem* item : Item("board")->childItems()) {
            if (item->objectName() != "square")
                continue;
            if (item->property("index").toInt() == 1 * 6 + 0)
                black = item;
            if (item->property("index").toInt() == 4 * 6 + 0)
                white = item;
        }
        QVERIFY(black && white);
        QVERIFY(black->y() > white->y());  // Black below White
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QCOMPARE(game_->selected(), 1 * 6 + 0);
        game_->leave();
    }

    // The replay's controls stay inside the window: Back, Next and a slider to any move.
    void replayControls() {
        game_->startLocal(6, 30, 40);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        game_->resign();
        QVERIFY(game_->startReplay());
        const QSize before = window_->size();
        for (const QSize size : {before, window_->minimumSize()}) {  // in the default and the smallest window
            window_->resize(size);
            QTRY_VERIFY(window_->contentItem()->width() == size.width() && window_->contentItem()->height() == size.height());
            for (const char* name : {"back", "next", "replaySlider"}) {
                QQuickItem* item = Item(name);
                QVERIFY2(item && item->isVisible(), name);
                const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
                const QString where = QString::asprintf("%s ends at %g, %g in %d x %d", name, r.right(), r.bottom(), size.width(), size.height());
                QVERIFY2(r.right() <= size.width() && r.bottom() <= size.height(), qPrintable(where));
            }
        }
        window_->resize(before);
        QTRY_COMPARE(window_->size(), before);
        QTest::keyClick(window_, Qt::Key_Right);  // the arrow keys step as Next and Back do
        QCOMPARE(game_->replayStep(), 1);
        QTest::keyClick(window_, Qt::Key_Left);
        QCOMPARE(game_->replayStep(), 0);
        QTest::keyClick(window_, Qt::Key_Left);  // nothing before the first move
        QCOMPARE(game_->replayStep(), 0);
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
        QTRY_VERIFY(board->property("queue").toList().isEmpty());  // then A4's turn, faster
        QCOMPARE(board->property("movingPiece").toInt(), int(PieceColor::WHITE));
        QVERIFY(board->property("waiting").toMap().isEmpty());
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

    // A long notice wraps inside its dialog instead of running out of it.
    void noticeWraps() {
        QObject* dialog = window_->findChild<QObject*>("notice");
        QVERIFY(dialog);
        emit game_->notice(QString("word ").repeated(60));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QQuickItem* text = Item("noticeText");
        QVERIFY(text->width() <= dialog->property("availableWidth").toReal());
        QVERIFY(text->property("lineCount").toInt() > 1);
        QTest::keyClick(window_, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("opened").toBool());
    }

    // New messages scroll into view while the end is in view; scrolled back, the view stays put.
    void messagesStayScrolledBack() {
        auto* model = qobject_cast<QStringListModel*>(game_->messageModel());
        QVERIFY(model);
        QQuickItem* view = Item("messages");
        const auto add = [&](int count) {
            for (int k = 0; k < count; k++) {
                const int row = model->rowCount();
                model->insertRows(row, 1);
                model->setData(model->index(row), QString("line %1").arg(row));
            }
        };
        add(80);
        QTRY_VERIFY(view->property("atYEnd").toBool());
        QMetaObject::invokeMethod(view, "positionViewAtBeginning");
        QTRY_VERIFY(view->property("atYBeginning").toBool());
        const qreal top = view->property("contentY").toReal();
        add(5);
        QTest::qWait(50);
        QCOMPARE(view->property("contentY").toReal(), top);
        QMetaObject::invokeMethod(view, "positionViewAtEnd");  // back at the end: following again
        add(5);
        QTRY_VERIFY(view->property("atYEnd").toBool());
        QCOMPARE(view->property("count").toInt(), model->rowCount());
        const QSize before = window_->size();  // following, a smaller window keeps the end in view
        window_->resize(window_->minimumSize());
        QTRY_VERIFY(window_->contentItem()->height() == window_->minimumHeight());
        QTRY_VERIFY(view->property("atYEnd").toBool());
        window_->resize(before);
        QTRY_COMPARE(window_->size(), before);
    }

    // The coordinates stay legible on the largest board in the smallest window: never under 9 px,
    // and spaced out where they would not fit side by side.
    void coordinatesLegible() {
        const QSize before = window_->size();
        window_->resize(window_->minimumSize());
        QTRY_VERIFY(window_->contentItem()->width() == window_->minimumWidth());
        game_->startLocal(26, 30, 40);
        QQuickItem* board = Item("board");
        QList<QQuickItem*> rows;
        for (QQuickItem* label : board->childItems())
            if (label->objectName() == "row" && label->isVisible())
                rows << label;
        QVERIFY(rows.size() >= 13);
        std::sort(rows.begin(), rows.end(), [](QQuickItem* a, QQuickItem* b) { return a->y() < b->y(); });
        for (qsizetype k = 0; k < rows.size(); k++) {
            QVERIFY(rows[k]->property("font").value<QFont>().pixelSize() >= 9);
            if (k > 0)
                QVERIFY(rows[k]->y() >= rows[k - 1]->y() + rows[k - 1]->height());  // no two overlap
        }
        game_->leave();
        window_->resize(before);
        QTRY_COMPARE(window_->size(), before);
    }

    // A piece chosen when the game ends is let go: no ring or targets left on the finished board.
    void selectionEndsWithTheGame() {
        game_->startLocal(6, 30, 40);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QCOMPARE(game_->selected(), 1 * 6 + 0);
        game_->resign();
        QCOMPARE(game_->selected(), -1);
        QVERIFY(game_->targets().isEmpty());
        CloseResult();
        game_->leave();
    }

    // Steps faster than their animations jump: the board is at the replay's move at once.
    void replayKeepsUp() {
        game_->startLocal(6, 30, 40);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 4));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 3));
        game_->resign();
        CloseResult();
        QVERIFY(game_->startReplay());
        QQuickItem* board = Item("board");
        QTest::keyClick(window_, Qt::Key_Right);
        QVERIFY(board->property("animating").toBool());  // one step: shown moving
        QTest::keyClick(window_, Qt::Key_Right);         // the next before it arrives: no queue, there at once
        QCOMPARE(game_->replayStep(), 2);
        QVERIFY(board->property("queue").toList().isEmpty());
        QVERIFY(!board->property("animating").toBool());
        QCOMPARE(game_->cells()[3 * 6 + 0].toInt(), int(PieceColor::WHITE));
        game_->leave();
    }

    // Replay clicked while the settlement waits for the last move's animation: it opens, not lost.
    void resultBeforeReplay() {
        game_->startLocal(6, 30, 1);  // the first move ends the game
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        QVERIFY(Item("board")->property("animating").toBool());
        ClickItem("replay");
        QCOMPARE(game_->mode(), int(GameController::Replay));
        CloseResult();
        game_->leave();
    }

    // Play again while the settlement waits for the last move's animation: it opens, not lost.
    void resultBeforePlayAgain() {
        game_->startLocal(6, 30, 1);  // the first move ends the game
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        QVERIFY(Item("board")->property("animating").toBool());
        ClickItem("again");
        QVERIFY(game_->playing());  // the next game
        CloseResult();
        game_->leave();
    }

    // The start panel: the colour list names its first choice; a problem goes with its tab.
    void startPanelDetails() {
        QQuickItem* color = Item("color");
        QString first;
        QVERIFY(QMetaObject::invokeMethod(color, "textAt", Q_RETURN_ARG(QString, first), Q_ARG(int, 0)));
        QCOMPARE(first, QString("Server decides"));
        QCOMPARE(color->property("currentValue").toString(), QString());  // and asks for no colour
        QQuickItem *tabs = Item("tabs"), *problem = Item("problem");
        tabs->setProperty("currentIndex", 1);
        problem->setProperty("text", "Bad user name");
        tabs->setProperty("currentIndex", 0);
        QCOMPARE(problem->property("text").toString(), QString());
    }

    // The buttons through a game, its end, a replay and leaving: usable when they should be, and
    // each does what it says when clicked.
    void buttons() {
        const auto enabled = [this](const char* name) { return Item(name)->isEnabled(); };
        game_->SetThinkTime(20);
        game_->startLocal(6, 30, 40);
        QVERIFY(enabled("ai") && enabled("resign") && !enabled("again") && !enabled("replay"));
        QVERIFY(Item("leave")->isVisible());
        ClickItem("ai");  // the AI plays for whoever is to move
        QVERIFY(game_->aiOn());
        QTRY_VERIFY(game_->State()->Info().num_round_ >= 2);
        ClickItem("ai");
        QVERIFY(!game_->aiOn());
        QTRY_VERIFY(!game_->thinking());
        ClickItem("resign");
        QVERIFY(!game_->playing());
        CloseResult();
        QVERIFY(!enabled("ai") && !enabled("resign") && enabled("again") && enabled("replay"));
        ClickItem("again");  // the same settings once more
        QVERIFY(game_->playing());
        QCOMPARE(game_->State()->Info().num_round_, 1u);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));  // a move to replay
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        ClickItem("resign");
        CloseResult();
        ClickItem("replay");
        QCOMPARE(game_->mode(), int(GameController::Replay));
        QVERIFY(!enabled("replay"));
        QVERIFY(QQuickTest::qWaitForPolish(window_));  // laid out again: New game where it is drawn
        ClickItem("leave");
        QCOMPARE(game_->mode(), int(GameController::Idle));
        QTRY_VERIFY(Item("start")->isVisible());
        game_->SetThinkTime(-1);
    }

    // The opponent chosen in the start panel is the one played: "AI, playing White" answers our
    // move by itself.
    void aiFromStartPanel() {
        QQuickItem* opponent = Item("opponent");
        opponent->setProperty("currentIndex", 1);
        QCOMPARE(opponent->property("currentValue").toString(), QString("WHITE"));
        game_->SetThinkTime(20);
        ClickItem("startButton");
        QCOMPARE(game_->mode(), int(GameController::Local));
        QVERIFY(game_->flipped());  // we play Black: turned, Black below
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 1));
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(0, 2));
        QTRY_COMPARE(game_->State()->Info().num_round_, 3u);  // White moved without a click
        QCOMPARE(game_->turn(), QString("BLACK"));
        game_->leave();
        opponent->setProperty("currentIndex", 0);
        game_->SetThinkTime(-1);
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
