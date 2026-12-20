#ifndef ONLINESESSION_H
#define ONLINESESSION_H

#include <QTcpSocket>
#include <optional>
#include "NetworkLibrary/networksocket.h"
#include "gamerecord.h"
#include "networklog.h"
#include "surakartacore.h"

/// A client of the course protocol: connects, asks for games (READY_OP), plays our moves, follows
/// the opponent's and the server's verdict, and keeps the record file and the network log.
/// The window and Client_Team_7 both play online through it.
class OnlineSession : public QObject {
    Q_OBJECT
   public:
    /// The record and log go under `folder` (record/client/Team_7.txt, log/client/Team_7.log).
    explicit OnlineSession(const QString& folder = ".", QObject* parent = nullptr);

    /// Connects and, once connected, sends READY_OP. `color` is "BLACK", "WHITE" or empty (the
    /// server decides); `room` is a number from 0 to 255.
    void Connect(const QString& host, quint16 port, const QString& name, const QString& color, const QString& room = "1");
    /// READY_OP again: another game on the same connection.
    void Ready();
    /// Sends our move and plays it; false (nothing sent) when it is not our turn in a game.
    bool Play(const SurakartaMove& move);
    /// Resigns the game, in our own turn (the server ignores it otherwise).
    void Resign();
    /// LEAVE_OP, then closes the connection.
    void Leave();

    bool InGame() const { return in_game_; }
    /// The game being played or the last one, as the rules see it; nullptr before the first.
    const SurakartaState* State() const { return state_ ? &*state_ : nullptr; }
    SurakartaPlayer Side() const { return side_; }
    /// Ours to move: in a game not yet over by the rules (our last move may have ended it while
    /// the server's END_OP is on its way) and our colour's turn.
    bool MyTurn() const { return in_game_ && state_ && !state_->Info().IsEnd() && state_->Info().current_player_ == side_; }
    QString Opponent() const { return opponent_; }
    QString RecordFile() const { return record_.FileName(); }

   signals:
    /// Every message, as sent or received.
    void message(bool sent, const NetworkData& data);
    /// READY_OP back: a game against Opponent(), we play Side().
    void started();
    /// A legal move has been played on State(), ours or the opponent's. An illegal one is not
    /// played: the server's END_OP follows.
    void moved(const SurakartaMove& move, bool mine);
    /// END_OP: State() holds the final position and the result.
    void ended(SurakartaEndReason reason, SurakartaPlayer winner);
    /// REJECT_OP: the server refused our READY_OP.
    void rejected(const QString& reason);
    /// The connection could not be made, or was lost (not after Leave()).
    void failed(const QString& error);

   private:
    void Receive(const NetworkData& data);
    void Send(const NetworkData& data);
    /// The move number for the log: 0 between games, not the last game's.
    unsigned int Step() const { return state_ && (in_game_ || end_due_) ? state_->Info().num_round_ : 0; }

    QTcpSocket* tcp_;
    NetworkSocket* socket_;
    QString name_, color_, room_, opponent_;
    SurakartaPlayer side_ = SurakartaPlayer::NONE;
    std::optional<SurakartaState> state_;
    bool in_game_ = false, leaving_ = false;
    bool end_due_ = false;  // the opponent's last move said END_OP follows: the game is not over until it does
    GameRecord record_;
    NetworkLog log_;
};

#endif  // ONLINESESSION_H
