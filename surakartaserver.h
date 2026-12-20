#ifndef SURAKARTASERVER_H
#define SURAKARTASERVER_H

#include <QHostAddress>
#include <QList>
#include <QTimer>
#include <optional>
#include "NetworkLibrary/networkserver.h"
#include "gamerecord.h"
#include "networklog.h"
#include "surakartacore.h"

/// The referee of one room: pairs two clients that send READY_OP, judges their moves, keeps
/// time and the record, and tells both how the game ended (the course protocol).
class SurakartaServer : public QObject {
    Q_OBJECT
   public:
    struct Options {
        unsigned int board_size = 6;
        unsigned int max_no_capture_round = 40;
        int timeout_ms = 3000;
        bool quit_when_empty = true;  // stop once a game has been played and every client has left
    };

    explicit SurakartaServer(Options options, QObject* parent = nullptr);
    bool Listen(quint16 port, const QHostAddress& address = QHostAddress::Any);
    quint16 Port() const { return server_->serverPort(); }

   signals:
    /// quit_when_empty: the last client has left after a game.
    void finished();

   private:
    struct Player {
        QTcpSocket* socket;
        QString address;  // read when it came: by the time Leave() runs the socket has forgotten it
        QString name;
        QString color;  // "BLACK", "WHITE" or "" until the game starts
        QString room;
        bool ready = false;
    };

    void Receive(QTcpSocket* socket, const NetworkData& data);
    void Leave(QTcpSocket* socket);
    void Ready(Player& player, const NetworkData& data);
    void Move(Player& player, const NetworkData& data);
    void Resign(Player& player);
    void Timeout();
    void StartGame();
    /// Sends END_OP to both, finishes the record and waits for READY_OP or LEAVE_OP again.
    void EndGame(const QString& move_reason);
    /// Logs with move number `step`, the current one if negative.
    void Send(QTcpSocket* socket, const NetworkData& data, int step = -1);
    void Reject(QTcpSocket* socket, const QString& name, const QString& reason);
    Player* Find(QTcpSocket* socket);
    /// Ready, and still connected.
    static bool Waiting(const Player& player);
    Player* Opponent(const Player& player);
    SurakartaPlayer ColorOf(const Player& player) const;
    unsigned int Step() const { return state_ ? state_->Info().num_round_ : 0; }

    Options options_;
    NetworkServer* server_;
    QTimer timer_;
    QList<Player> players_;                // connected clients; the first two ready play
    std::optional<SurakartaState> state_;  // the game being played
    GameRecord record_{"server"};
    NetworkLog log_{"server"};
    bool played_ = false;
};

#endif  // SURAKARTASERVER_H
