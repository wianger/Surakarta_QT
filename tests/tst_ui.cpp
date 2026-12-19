// The QML window itself: it loads, the start panel starts a game, the board takes clicks where
// its squares are drawn and scales with the window.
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

    void scales() {
        const qreal before = Item("board")->property("unit").toReal();
        window_->resize(window_->width() + 300, window_->height() + 300);
        QTRY_VERIFY(Item("board")->property("unit").toReal() > before);
        QTest::mouseClick(window_, Qt::LeftButton, {}, Square(1, 4));  // White's piece, where it is now drawn
        QCOMPARE(game_->selected(), 4 * 6 + 1);
    }
};

QTEST_MAIN(TestUi)
#include "tst_ui.moc"
