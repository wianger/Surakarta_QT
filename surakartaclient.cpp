#include "surakartaclient.h"
#include "surakartacommon.h"

SurakartaClient::SurakartaClient(QString name, QString color, QObject* parent)
    : QObject(parent), name_(std::move(name)), color_(std::move(color)), tcp_(new QTcpSocket(this)), socket_(new NetworkSocket(tcp_, this)) {
    connect(socket_, &NetworkSocket::receive, this, &SurakartaClient::Receive);
    connect(socket_, &NetworkSocket::parseError, this, [this](const InvalidMessage& message) {
        log_.Note("unreadable message: " + QString::fromUtf8(message.messageReceived()));
    });
    connect(tcp_, &QTcpSocket::connected, this, [this] {
        log_.Note("connected to " + tcp_->peerAddress().toString() + ":" + QString::number(tcp_->peerPort()));
        Send(NetworkData(OPCODE::READY_OP, name_, color_, "1"));
    });
    connect(tcp_, &QTcpSocket::errorOccurred, this, [this] {
        log_.Note("network error: " + tcp_->errorString());
        Finish(1);
    });
    connect(tcp_, &QTcpSocket::disconnected, this, [this] { Finish(1); });
}

void SurakartaClient::Connect(const QString& host, quint16 port) {
    log_.Note("connecting to " + host + ":" + QString::number(port) + " as " + (color_.isEmpty() ? "any color" : color_));
    socket_->hello(host, port);
}

void SurakartaClient::Send(const NetworkData& data) {
    log_.Message(Step(), true, tcp_->peerAddress().toString(), data);
    socket_->send(data);
}

void SurakartaClient::Receive(const NetworkData& data) {
    log_.Message(Step(), false, tcp_->peerAddress().toString(), data);
    switch (data.op) {
        case OPCODE::READY_OP:  // the game starts: data2 is our colour
            side_ = data.data2 == "BLACK" ? SurakartaPlayer::BLACK : SurakartaPlayer::WHITE;
            state_.emplace();
            if (!record_.Start())
                log_.Note("cannot write the record " + record_.FileName());
            log_.Note("game starts against " + data.data1 + ", playing " + data.data2);
            Play();
            break;
        case OPCODE::MOVE_OP:  // the opponent's move
            if (!state_)
                break;
            record_.Add(data.data1, data.data2);
            state_->Move(SurakartaMove(StringToPosition(data.data1), StringToPosition(data.data2), state_->Info().current_player_));
            if (data.data3 != "998244353")  // otherwise END_OP follows
                Play();
            break;
        case OPCODE::END_OP: {
            const auto reason = static_cast<SurakartaEndReason>(data.data2.toInt());
            record_.Finish(reason);
            log_.Note("game over: end reason " + data.data2 + ", winner " + data.data3 + ", record " + record_.FileName());
            Send(NetworkData(OPCODE::LEAVE_OP, name_, "", ""));
            Finish(0);
            break;
        }
        case OPCODE::REJECT_OP:
            log_.Note("rejected: " + data.data2);
            Finish(1);
            break;
        default:
            break;
    }
}

void SurakartaClient::Play() {
    if (!state_ || state_->Info().IsEnd() || state_->Info().current_player_ != side_)
        return;
    SurakartaState& state = *state_;
    const SurakartaMove move = agent_.CalculateMove(state);
    const QString from = PositionToString(move.from), to = PositionToString(move.to);
    record_.Add(from, to);
    Send(NetworkData(OPCODE::MOVE_OP, from, to, ""));  // logged with this move's number
    state.Move(move);
}

void SurakartaClient::Finish(int code) {
    if (done_)
        return;
    done_ = true;
    if (record_.IsOpen())  // the connection ended in the middle of a game
        log_.Note("the connection ended during the game");
    tcp_->flush();
    tcp_->disconnectFromHost();
    emit finished(code);
}
