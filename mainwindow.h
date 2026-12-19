#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#pragma once
#include <settings.h>
#include <surakartagame.h>
#include <QFile>
#include <QMainWindow>
#include <QMessageBox>
#include <QStringList>
#include <QTimer>
#include <limits>
#include "NetworkLibrary/networksocket.h"
#include "gamerecord.h"
#include "networklog.h"
#include "surakartaagent.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

// Thinking time per AI move: online well inside the server's 3 s, locally quick enough to watch.
inline constexpr int kOnlineThinkMs = 1000;
inline constexpr int kLocalThinkMs = 500;

class MainWindow : public QMainWindow {
    Q_OBJECT

   public:
    MainWindow(unsigned int b = kDefaultBoardSize, unsigned int c = kDefaultCountdown, unsigned int round = kDefaultMaxNoCaptureRound, QWidget* parent = nullptr);
    ~MainWindow() override;
    void updatePlayerInfo();
    /// Ends the game: records the result, finishes the record file and shows the settlement.
    void gameOver(SurakartaEndReason reason, SurakartaPlayer winner);
    void endGame();
    void restartGame();
    void newGame();
    bool loadRecord();
    SurakartaMove replayMove(qsizetype k) const;
    void showStep(qsizetype n, bool animate_last);
    void connected_successfully();
    void connectToServer();
    void disconnectFromServer();
    void sendMessage(OPCODE, const QString&, const QString&, const QString&);
    void receiveMessage(const NetworkData&);
    /// Records and shows a move; `mine` (not the opponent's from the server) is also sent online.
    void Move(SurakartaMove, bool mine = true);
    /// The winner's pieces minus the loser's; 0 without a winner.
    int netPieces() const;
    /// Ends the record file with the end reason's letter and "#", and closes it.
    void finishRecord(SurakartaEndReason reason);
    void SetNetInfo(const QString&, const QString&, const QString&, const QString&, const QString&);
    /// Online the server keeps time: no local countdown until READY_OP.
    void SetNet(bool t) {
        is_net = t;
        think_ms_ = t ? kOnlineThinkMs : kLocalThinkMs;
        if (t)
            timer->stop();
    }
    void play();
    /// The game as the rules see it.
    const SurakartaState& State() const { return game->State(); }
    /// Thinking time per AI move from now on, and whether a search is running.
    void SetThinkTime(int ms) { think_ms_ = ms; }
    bool Thinking() const { return thinking_; }

   private:
    Ui::MainWindow* ui;
    SurakartaGame* game;
    unsigned int restTime;
    unsigned int board_size_, countdown_, max_no_capture_round_;  // this window's games
    QTimer *timer, *_play, *_ai;
    NetworkSocket* socket;
    std::shared_ptr<SurakartaAgent> agent_ = std::make_shared<SurakartaAgent>();  // shared with its search thread
    bool thinking_ = false;                                                       // a search is running
    int think_ms_ = kLocalThinkMs;
    quint64 game_id_ = 0;  // changes with every new game, so a late search result is dropped
    int _port;
    QString _ip = "127.0.0.1", _username, _room;
    bool is_ai = false, is_net = false, file_open = false, is_appear = false;
    GameRecord record_{"client"};
    NetworkLog log_{"client"};
    QStringList replay_;  // the record's moves ("A1-B2") while replaying
    qsizetype step = 0;   // moves of replay_ shown on the board

   private slots:
    void aiMove();
    void updateCountdown();
    void onSendMsgClicked();
    void onPromptClicked();
    void canclePrompt();
    void on_ai_clicked();
    void on_resigne_clicked();
    void on_reappear_clicked();
    void on_next_clicked();
    void on_back_clicked();
    void on_jump_clicked();
    void onMoveClicked();
};

#endif  // MAINWINDOW_H
