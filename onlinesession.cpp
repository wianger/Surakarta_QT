#include "onlinesession.h"
#include "surakartacommon.h"

OnlineSession::OnlineSession(const QString& folder, QObject* parent)
    : QObject(parent), tcp_(new QTcpSocket), socket_(new NetworkSocket(tcp_, this)), record_("client", folder), log_("client", folder) {
    connect(socket_, &NetworkSocket::receive, this, &OnlineSession::Receive);
    connect(socket_, &NetworkSocket::parseError, this, [this](const InvalidMessage& message) {
        log_.Note("unreadable message: " + QString::fromUtf8(message.messageReceived()));
    });
    connect(tcp_, &QTcpSocket::connected, this, [this] {
        log_.Note("connected to " + tcp_->peerAddress().toString() + ":" + QString::number(tcp_->peerPort()));
        Ready();
    });
    connect(tcp_, &QTcpSocket::errorOccurred, this, [this] {
        if (leaving_)
            return;
        leaving_ = true;  // one report is enough
        in_game_ = false;
        log_.Note("network error: " + tcp_->errorString());
        emit failed(tcp_->errorString());
    });
}

void OnlineSession::Connect(const QString& host, quint16 port, const QString& name, const QString& color, const QString& room) {
    name_ = name;
    color_ = color;
    room_ = room;
    leaving_ = false;
    log_.Note("connecting to " + host + ":" + QString::number(port) + " as " + (color.isEmpty() ? "any color" : color));
    socket_->hello(host, port);
}

void OnlineSession::Ready() {
    Send(NetworkData(OPCODE::READY_OP, name_, color_, room_));
}

void OnlineSession::Send(const NetworkData& data) {
    log_.Message(Step(), true, tcp_->peerAddress().toString(), data);
    emit message(true, data);
    socket_->send(data);
}

bool OnlineSession::Play(const SurakartaMove& move) {
    if (!MyTurn() || !state_)
        return false;
    SurakartaState& state = *state_;
    const QString from = PositionToString(move.from), to = PositionToString(move.to);
    record_.Add(from, to);
    Send(NetworkData(OPCODE::MOVE_OP, from, to, ""));  // logged with this move's number
    if (state.Move(move).IsLegal())
        emit moved(move, true);
    return true;
}

void OnlineSession::Resign() {
    if (in_game_)
        Send(NetworkData(OPCODE::RESIGN_OP, "", "", ""));
}

void OnlineSession::Leave() {
    leaving_ = true;
    in_game_ = false;
    if (tcp_->state() == QAbstractSocket::ConnectedState) {
        Send(NetworkData(OPCODE::LEAVE_OP, name_, "", ""));
        tcp_->flush();
    }
    socket_->bye();
}

void OnlineSession::Receive(const NetworkData& data) {
    log_.Message(Step(), false, tcp_->peerAddress().toString(), data);
    emit message(false, data);
    switch (data.op) {
        case OPCODE::READY_OP:  // the game starts: data1 is the opponent, data2 our colour
            opponent_ = data.data1;
            side_ = data.data2 == "BLACK" ? SurakartaPlayer::BLACK : SurakartaPlayer::WHITE;
            state_.emplace();
            in_game_ = true;
            if (!record_.Start())
                log_.Note("cannot write the record " + record_.FileName());
            log_.Note("game starts against " + data.data1 + ", playing " + data.data2);
            emit started();
            break;
        case OPCODE::MOVE_OP: {  // the opponent's move
            if (!in_game_ || !state_)
                break;
            SurakartaState& state = *state_;
            record_.Add(data.data1, data.data2);
            const SurakartaMove move(StringToPosition(data.data1), StringToPosition(data.data2), state.Info().current_player_);
            const bool legal = state.Move(move).IsLegal();
            if (data.data3 == "998244353")  // END_OP follows: no more moves
                in_game_ = false;
            if (legal)
                emit moved(move, false);
            break;
        }
        case OPCODE::END_OP: {
            const auto reason = static_cast<SurakartaEndReason>(data.data2.toInt());
            const auto winner = static_cast<SurakartaPlayer>(data.data3.toInt());
            in_game_ = false;
            if (!state_)  // an END_OP without a game
                break;
            state_->End(reason, winner);  // the server's verdict, also for a timeout or resignation
            record_.Finish(reason);       // started at READY_OP: "T#" even before the first move
            log_.Note("game over: end reason " + data.data2 + ", winner " + data.data3 + ", record " + record_.FileName());
            emit ended(reason, winner);
            break;
        }
        case OPCODE::REJECT_OP:
            log_.Note("rejected: " + data.data2);
            emit rejected(data.data2);
            break;
        default:
            break;
    }
}
