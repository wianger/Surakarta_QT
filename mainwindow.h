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

/// The game window, for local and online play and for replaying the last record. Locally the
/// window keeps time and judges the end; online the server does, and the window follows its
/// messages. Writes record/client/Team_7.txt and, online, log/client/Team_7.log.
class MainWindow : public QMainWindow {
    Q_OBJECT

   public:
    MainWindow(unsigned int b = kDefaultBoardSize, unsigned int c = kDefaultCountdown, unsigned int round = kDefaultMaxNoCaptureRound, QWidget* parent = nullptr);
    ~MainWindow() override;
    /// Shows whose turn it is.
    void updatePlayerInfo();
    /// Ends the game: records the result, finishes the record file and shows the settlement.
    void gameOver(SurakartaEndReason reason, SurakartaPlayer winner);
    /// Shows the settlement (also in the message panel and on the clipboard) and offers another game.
    void endGame();
    /// Another game: locally after new settings, online by sending READY_OP again.
    void restartGame();
    /// A fresh game and board widget in this window.
    void newGame();
    /// Reads the record file's moves for replaying; false (with a message) if there are none.
    bool loadRecord();
    /// Move k of the record being replayed (Black plays the even ones).
    SurakartaMove replayMove(qsizetype k) const;
    /// The board after the record's first n moves; the last one animated if asked.
    void showStep(qsizetype n, bool animate_last);
    /// Connected: READY_OP with the name, colour and room from the login.
    void connected_successfully();
    void connectToServer();
    /// LEAVE_OP, then closes the connection.
    void disconnectFromServer();
    /// Sends a message to the server, shows it in the panel and logs it.
    void sendMessage(OPCODE, const QString&, const QString&, const QString&);
    /// A message from the server: the game starts, the opponent moved, the game ended, or rejected.
    void receiveMessage(const NetworkData&);
    /// Records and shows a move; `mine` (not the opponent's from the server) is also sent online.
    void Move(SurakartaMove, bool mine = true);
    /// The winner's pieces minus the loser's; 0 without a winner.
    int netPieces() const;
    /// Ends the record file with the end reason's letter and "#", and closes it.
    void finishRecord(SurakartaEndReason reason);
    /// User name, colour ("BLACK", "WHITE" or empty), room, port and server address.
    void SetNetInfo(const QString&, const QString&, const QString&, const QString&, const QString&);
    /// Online the server keeps time: no local countdown until READY_OP.
    void SetNet(bool t) {
        is_net = t;
        think_ms_ = t ? kOnlineThinkMs : kLocalThinkMs;
        if (t)
            timer->stop();
    }
    /// One step of the automatic replay; pauses at the end of the record.
    void play();
    /// The game as the rules see it.
    const SurakartaState& State() const { return game->State(); }
    /// Thinking time per AI move from now on, and whether a search is running.
    void SetThinkTime(int ms) { think_ms_ = ms; }
    bool Thinking() const { return thinking_; }

   private:
    Ui::MainWindow* ui;
    SurakartaGame* game;
    unsigned int restTime;                                        // seconds left for this move
    unsigned int board_size_, countdown_, max_no_capture_round_;  // this window's games
    QTimer *timer, *_play, *_ai;                                  // countdown (1 s), automatic replay, local AI moves
    NetworkSocket* socket;
    std::shared_ptr<SurakartaAgent> agent_ = std::make_shared<SurakartaAgent>();  // shared with its search thread
    bool thinking_ = false;                                                       // a search is running
    int think_ms_ = kLocalThinkMs;
    quint64 game_id_ = 0;  // changes with every new game, so a late search result is dropped
    int _port;
    QString _ip = "127.0.0.1", _username, _room;
    // is_ai: the AI plays our moves; is_net: online; file_open: this game's record is started;
    // is_appear: the automatic replay is running.
    bool is_ai = false, is_net = false, file_open = false, is_appear = false;
    GameRecord record_{"client"};
    NetworkLog log_{"client"};
    QStringList replay_;  // the record's moves ("A1-B2") while replaying
    qsizetype step = 0;   // moves of replay_ shown on the board

   private slots:
    /// Starts the AI on a worker thread for the player to move (online only in our own turn).
    void aiMove();
    /// Every second: the countdown; locally, a timeout at zero.
    void updateCountdown();
    void onSendMsgClicked();
    /// A piece was selected: highlights where it can go.
    void onPromptClicked();
    /// The selection was cancelled.
    void canclePrompt();
    void on_ai_clicked();
    void on_resigne_clicked();
    void on_reappear_clicked();
    void on_next_clicked();
    void on_back_clicked();
    void on_jump_clicked();
    /// A target was clicked: plays the move (online only in our own turn).
    void onMoveClicked();
};

#endif  // MAINWINDOW_H
