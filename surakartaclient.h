#ifndef SURAKARTACLIENT_H
#define SURAKARTACLIENT_H

#include <QTcpSocket>
#include <memory>
#include <optional>
#include "NetworkLibrary/networksocket.h"
#include "gamerecord.h"
#include "networklog.h"
#include "surakartaagent.h"

/// A client without a window, for the course's automatic tests: connects, sends READY_OP,
/// lets the AI play every move, writes the record and leaves after one game.
class SurakartaClient : public QObject {
    Q_OBJECT
   public:
    /// `color` is "BLACK", "WHITE" or "" (the server decides).
    SurakartaClient(QString name, QString color, QObject* parent = nullptr);
    void Connect(const QString& host, quint16 port);

   signals:
    /// The game is over and the record written (0), or it could not be played (1).
    void finished(int code);

   private:
    void Receive(const NetworkData& data);
    void Send(const NetworkData& data);
    void Play();  // the AI's move, if it is our turn
    void Finish(int code);
    unsigned int Step() const { return state_ ? state_->Info().num_round_ : 0; }

    QString name_, color_;
    QTcpSocket* tcp_;
    NetworkSocket* socket_;
    SurakartaPlayer side_ = SurakartaPlayer::NONE;
    std::optional<SurakartaState> state_;
    SurakartaAgent agent_{std::chrono::milliseconds(90)};  // the course's tests: at most 0.1 s a move
    GameRecord record_{"client"};
    NetworkLog log_{"client"};
    bool done_ = false;
};

#endif  // SURAKARTACLIENT_H
