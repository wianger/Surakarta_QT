#include "surakartaserver.h"
#include <QRegularExpression>
#include "surakartacommon.h"

namespace {

template <typename Enum>
QString Number(Enum value) {
    return QString::number(static_cast<int>(value));
}

QString Peer(QTcpSocket* socket) {
    bool v4 = false;  // an IPv4 client on a dual-stack socket shows as ::ffff:1.2.3.4
    const quint32 ip = socket->peerAddress().toIPv4Address(&v4);
    return v4 ? QHostAddress(ip).toString() : socket->peerAddress().toString();
}

}  // namespace

SurakartaServer::SurakartaServer(Options options, QObject* parent)
    : QObject(parent), options_(options), server_(new NetworkServer(this)) {
    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);  // a coarse timer may fire up to 5% early: 150 ms of 3 s
    connect(&timer_, &QTimer::timeout, this, &SurakartaServer::Timeout);
    connect(server_, &NetworkServer::receive, this, &SurakartaServer::Receive);
    // Queued: a send to a connection the peer has already reset closes it at once, inside the loops
    // over players_ in StartGame() and EndGame(); Leave() then runs after them, not within.
    connect(server_, &NetworkServer::leave, this, &SurakartaServer::Leave, Qt::QueuedConnection);
    connect(server_, &NetworkServer::join, this, [this](QTcpSocket* socket) {
        log_.Note("connected " + Peer(socket) + ":" + QString::number(socket->peerPort()));
        players_.append({socket, Peer(socket), "", "", "", false});
    });
    connect(server_, &NetworkServer::parseError, this, [this](const InvalidMessage& message) {
        log_.Note("unreadable message: " + QString::fromUtf8(message.messageReceived()));
    });
}

bool SurakartaServer::Listen(quint16 port, const QHostAddress& address) {
    if (!server_->listen(address, port)) {
        log_.Note("cannot listen on port " + QString::number(port) + ": " + server_->errorString());
        return false;
    }
    log_.Note("listening on port " + QString::number(server_->serverPort()));
    return true;
}

SurakartaServer::Player* SurakartaServer::Find(QTcpSocket* socket) {
    for (Player& player : players_)
        if (player.socket == socket)
            return &player;
    return nullptr;
}

bool SurakartaServer::Waiting(const Player& player) {
    // Not one whose connection has closed: its Leave() is queued, it may not have run yet.
    return player.ready && player.socket->state() == QAbstractSocket::ConnectedState;
}

SurakartaServer::Player* SurakartaServer::Opponent(const Player& player) {
    for (Player& other : players_)
        if (other.socket != player.socket && Waiting(other))
            return &other;
    return nullptr;
}

SurakartaPlayer SurakartaServer::ColorOf(const Player& player) const {
    return player.color == "BLACK" ? SurakartaPlayer::BLACK : player.color == "WHITE" ? SurakartaPlayer::WHITE
                                                                                      : SurakartaPlayer::NONE;
}

void SurakartaServer::Send(QTcpSocket* socket, const NetworkData& data, int step) {
    log_.Message(step < 0 ? Step() : static_cast<unsigned int>(step), true, Peer(socket), data);
    server_->send(socket, data);
}

void SurakartaServer::Reject(QTcpSocket* socket, const QString& name, const QString& reason) {
    log_.Note("reject " + Peer(socket) + ": " + reason);
    Send(socket, NetworkData(OPCODE::REJECT_OP, name, reason, ""));
}

void SurakartaServer::Receive(QTcpSocket* socket, const NetworkData& data) {
    log_.Message(Step(), false, Peer(socket), data);
    Player* player = Find(socket);
    if (!player)
        return;
    switch (data.op) {
        case OPCODE::READY_OP:
            Ready(*player, data);
            break;
        case OPCODE::MOVE_OP:
            Move(*player, data);
            break;
        case OPCODE::RESIGN_OP:
            Resign(*player);
            break;
        case OPCODE::LEAVE_OP:
            socket->disconnectFromHost();  // Leave() follows when the connection closes
            break;
        default:
            break;
    }
}

void SurakartaServer::Ready(Player& player, const NetworkData& data) {
    if (player.socket->state() != QAbstractSocket::ConnectedState)
        return;  // leaving (LEAVE_OP came first in the same read): no one to play
    static const QRegularExpression name("^[A-Za-z0-9_]*$");
    bool room_ok = true;
    const int room = data.data3.isEmpty() ? 1 : data.data3.toInt(&room_ok);
    QString why;
    if (state_)
        why = "a game is being played";
    else if (player.ready)
        why = "already ready";
    else if (!name.match(data.data1).hasMatch())
        why = "bad user name";
    else if (!data.data2.isEmpty() && data.data2 != "BLACK" && data.data2 != "WHITE")
        why = "bad color";
    else if (!room_ok || room < 0 || room > 255)
        why = "bad room";
    else if (Player* other = Opponent(player); other && !data.data2.isEmpty() && other->color == data.data2)
        why = "color taken";
    if (!why.isEmpty()) {
        Reject(player.socket, data.data1, why.replace(' ', '_'));  // no spaces in data fields
        return;
    }
    player.name = data.data1;
    player.color = data.data2;
    player.room = QString::number(room);
    player.ready = true;
    if (Opponent(player))
        StartGame();
}

void SurakartaServer::StartGame() {
    QList<Player*> ready;
    for (Player& player : players_)
        if (Waiting(player))
            ready.append(&player);
    Player &first = *ready[0], &second = *ready[1];
    // An empty colour is the other one's opposite; both empty: the first to connect plays Black.
    if (first.color.isEmpty() && second.color.isEmpty())
        first.color = "BLACK";
    if (first.color.isEmpty())
        first.color = second.color == "BLACK" ? "WHITE" : "BLACK";
    if (second.color.isEmpty())
        second.color = first.color == "BLACK" ? "WHITE" : "BLACK";

    state_.emplace(options_.board_size, options_.max_no_capture_round);
    played_ = true;
    if (!record_.Start())
        log_.Note("cannot write the record " + QFileInfo(record_.FileName()).absoluteFilePath());
    log_.Note("game starts: " + first.color + " " + first.name + ", " + second.color + " " + second.name);
    Send(first.socket, NetworkData(OPCODE::READY_OP, second.name, first.color, first.room));
    Send(second.socket, NetworkData(OPCODE::READY_OP, first.name, second.color, second.room));
    timer_.start(options_.timeout_ms);  // Black's clock
}

void SurakartaServer::Move(Player& player, const NetworkData& data) {
    if (!state_ || !player.ready)
        return;
    SurakartaState& state = *state_;
    Player* other = Opponent(player);
    const SurakartaMove move(StringToPosition(data.data1), StringToPosition(data.data2), ColorOf(player));
    const int step = static_cast<int>(Step());
    const SurakartaMoveResponse response = state.Move(move);
    record_.Add(data.data1, data.data2);
    // Even an illegal move goes to the opponent first; "998244353" says END_OP follows.
    if (other)
        Send(other->socket, NetworkData(OPCODE::MOVE_OP, data.data1, data.data2, response.IsEnd() ? "998244353" : ""), step);
    if (response.IsEnd())
        EndGame(Number(response.move_reason_));
    else
        timer_.start(options_.timeout_ms);
}

void SurakartaServer::Resign(Player& player) {
    // Only in the player's own turn; otherwise it is ignored (the protocol).
    if (!state_ || !player.ready || ColorOf(player) != state_->Info().current_player_)
        return;
    state_->End(SurakartaEndReason::RESIGN, ReverseColor(ColorOf(player)));
    EndGame("");
}

void SurakartaServer::Timeout() {
    if (!state_)
        return;
    state_->End(SurakartaEndReason::TIMEOUT, ReverseColor(state_->Info().current_player_));
    EndGame("");
}

void SurakartaServer::EndGame(const QString& move_reason) {
    timer_.stop();
    if (!state_)
        return;
    const SurakartaGameInfo info = state_->Info();
    const unsigned int moves = state_->MovesPlayed();
    record_.Finish(info.end_reason_);
    const NetworkData end(OPCODE::END_OP, move_reason, Number(info.end_reason_), Number(info.winner_));
    for (Player& player : players_)
        if (player.ready && player.socket->state() == QAbstractSocket::ConnectedState)
            Send(player.socket, end);
    log_.Note("game over after " + QString::number(moves) +
              " moves: " + Number(info.end_reason_) + ", winner " + Number(info.winner_));
    state_.reset();
    for (Player& player : players_) {  // READY_OP again for another game
        player.ready = false;
        player.color.clear();
    }
}

void SurakartaServer::Leave(QTcpSocket* socket) {
    Player* player = Find(socket);
    log_.Note("disconnected " + (player ? player->address : Peer(socket)));
    if (player) {
        // Leaving during a game counts as resigning, whoever's turn it is.
        if (state_ && player->ready) {
            state_->End(SurakartaEndReason::RESIGN, ReverseColor(ColorOf(*player)));
            player->ready = false;
            EndGame("");
        }
        players_.removeIf([socket](const Player& p) { return p.socket == socket; });
    }
    socket->deleteLater();
    if (options_.quit_when_empty && played_ && players_.isEmpty())
        emit finished();
}
