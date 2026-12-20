#ifndef GAMECONTROLLER_H
#define GAMECONTROLLER_H

#include <QtQml/qqmlregistration.h>
#include <QObject>
#include <QPointF>
#include <QStringListModel>
#include <QTimer>
#include <QVariantList>
#include <chrono>
#include <memory>
#include <optional>
#include "gamerecord.h"
#include "onlinesession.h"
#include "surakartaagent.h"
#include "surakartacommon.h"

// Thinking time per AI move: online well inside the server's 3 s, locally quick enough to watch.
inline constexpr int kOnlineThinkMs = 1000;
inline constexpr int kLocalThinkMs = 500;

/// What the window shows and does, for QML: a local game, an online game (through
/// OnlineSession) or the replay of the last record. Squares are numbered y * boardSize + x.
/// Only legal moves can be clicked: a piece of the player to move (ours online), then one of
/// its targets; anything else changes or clears the selection. Locally the AI can play one side
/// (or both with "AI play").
class GameController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int mode READ mode NOTIFY changed)
    Q_PROPERTY(int boardSize READ boardSize NOTIFY changed)
    Q_PROPERTY(QVariantList cells READ cells NOTIFY changed)
    Q_PROPERTY(int selected READ selected NOTIFY changed)
    Q_PROPERTY(QVariantList targets READ targets NOTIFY changed)
    Q_PROPERTY(bool flipped READ flipped NOTIFY changed)
    Q_PROPERTY(QString turn READ turn NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(int timeLeft READ timeLeft NOTIFY clockChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(bool aiOn READ aiOn NOTIFY changed)
    Q_PROPERTY(bool thinking READ thinking NOTIFY changed)
    Q_PROPERTY(int replayStep READ replayStep NOTIFY changed)
    Q_PROPERTY(int replayLength READ replayLength NOTIFY changed)
    Q_PROPERTY(QString result READ result NOTIFY changed)
    Q_PROPERTY(QAbstractItemModel* messages READ messageModel CONSTANT)

   public:
    enum Mode { Idle,
                Local,
                Online,
                Replay };
    Q_ENUM(Mode)

    /// The record and log go under `folder`.
    explicit GameController(QObject* parent = nullptr);
    GameController(const QString& folder, QObject* parent);
    /// Closing the window online: LEAVE_OP first, as the protocol asks.
    ~GameController() override;

    int mode() const { return mode_; }
    int boardSize() const { return state_ ? static_cast<int>(state_->Size()) : static_cast<int>(kDefaultBoardSize); }
    QVariantList cells() const;
    int selected() const { return selected_; }
    QVariantList targets() const;
    /// Our side is Black (against the AI, or online): the board is shown turned, Black at the bottom;
    /// a replay keeps the view of the last game played.
    bool flipped() const;
    QString turn() const;
    QString status() const;
    int timeLeft() const { return time_left_; }
    bool playing() const;
    bool aiOn() const { return ai_on_; }
    bool thinking() const { return thinking_; }
    int replayStep() const { return static_cast<int>(replay_step_); }
    int replayLength() const { return static_cast<int>(replay_.size()); }
    QString result() const { return result_; }
    /// The messages: network traffic and events, the last 300. A model, so that the view keeps its
    /// place when a line is added.
    QAbstractItemModel* messageModel() { return &messages_; }
    QStringList messages() const { return messages_.stringList(); }
    const SurakartaState* State() const { return state_ ? &*state_ : nullptr; }

    /// A local game; returns what is wrong with the settings, or an empty string when it started.
    /// `aiSide` is "BLACK" or "WHITE" for a game against the AI, empty for two players.
    Q_INVOKABLE QString startLocal(int boardSize, int seconds, int maxNoCaptureRound, const QString& aiSide = {});
    /// An online game; returns what is wrong with the fields, or an empty string when connecting.
    Q_INVOKABLE QString startOnline(const QString& host, int port, const QString& name, const QString& color, const QString& room);
    Q_INVOKABLE void clickSquare(int x, int y);
    Q_INVOKABLE void setAi(bool on);
    Q_INVOKABLE void resign();
    /// Another game after one ended: the same settings locally, READY_OP online.
    Q_INVOKABLE void playAgain();
    /// Back to the start: leaves an online game, stops a local one or a replay.
    Q_INVOKABLE void leave();
    /// Replays the last record from its first move; false (with a notice) if there is none.
    Q_INVOKABLE bool startReplay();
    /// The replay after its first n moves.
    Q_INVOKABLE void replayGo(int n);
    /// Thinking time per AI move from now on (tests); by default 0.5 s locally, 1 s online.
    void SetThinkTime(int ms) { think_ms_ = ms; }

   signals:
    /// Anything but the clock and the messages, which have their own: a tick or a line does not make
    /// QML read the whole board again.
    void changed();
    void clockChanged();
    /// A legal move was played: QML animates it along `route` (square coordinates, x then y) at
    /// an even speed for `duration` ms, showing `captured` (a colour, or -1) on the target square
    /// until the piece, of colour `piece`, arrives. A move played during another's animation
    /// waits for it.
    void moved(int to, const QVariantList& route, int captured, int duration, int piece);
    /// The board changed with no move to animate (a new game, leaving, a jump in the replay): QML
    /// stops any animation, and drops a settlement still waiting for one.
    void cleared();
    /// The game is over; `text` is the settlement (also in the messages and on the clipboard).
    void gameOver(const QString& text);
    /// Something the player should know: a rejection, a lost connection, no record to replay.
    void notice(const QString& text);

   private:
    bool MyTurn() const;  // a player who may move now: locally whoever is to move, online us
    /// The AI moves now: the AI's side locally, or ours when "AI play" is on.
    bool AiMoves() const;
    void Play(const SurakartaMove& move);
    void Show(const SurakartaMove& move, int captured, const SurakartaState& before);
    void Finish(SurakartaEndReason reason, SurakartaPlayer winner);
    /// A full countdown, running after `delay_ms` (locally, the last move's animation).
    void StartClock(int delay_ms = 0);
    void Tick();
    void Think();
    void Note(const QString& text);
    void Clear();  // the board changed with no move to animate: cleared(), no animation pending
    /// The route's points, and its length in squares.
    QVariantList Route(const SurakartaState& before, const SurakartaMove& move, qreal& length) const;

    Mode mode_ = Idle;
    std::optional<SurakartaState> state_;
    int selected_ = -1;
    unsigned int seconds_ = kDefaultCountdown, max_round_ = kDefaultMaxNoCaptureRound;
    int time_left_ = 0;
    bool ai_on_ = false, thinking_ = false;
    SurakartaPlayer ai_side_ = SurakartaPlayer::NONE;  // locally, the side the AI plays (NONE: two players)
    int think_ms_ = -1;                                // -1: the default for the mode
    bool game_flipped_ = false;                        // the last game's view, kept for its replay
    // When the moves played so far will have been animated: locally a move's countdown starts then.
    std::chrono::steady_clock::time_point shown_at_;
    quint64 game_id_ = 0;  // changes with every game, so a late search result is dropped
    QString result_;
    QStringListModel messages_;
    std::vector<SurakartaMove> replay_;
    std::size_t replay_step_ = 0;
    GameRecord record_;
    OnlineSession* session_;
    QTimer clock_;
    std::shared_ptr<SurakartaAgent> agent_ = std::make_shared<SurakartaAgent>();  // shared with its search thread
};

#endif  // GAMECONTROLLER_H
