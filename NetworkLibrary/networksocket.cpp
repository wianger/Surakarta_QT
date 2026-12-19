#include "networksocket.h"
#include <QtCore>

NetworkSocket::NetworkSocket(QTcpSocket* socket, QObject* parent)
    : QObject(parent), socket(socket) {
    this->socket->setParent(this);
    connect(this->base(), &QAbstractSocket::readyRead, this, &NetworkSocket::receiveData);
}

QTcpSocket* NetworkSocket::base() const {
    return this->socket;
}

void NetworkSocket::hello(const QString& host, quint16 port) {
    this->socket->abort();
    this->socket->connectToHost(host, port);
}

void NetworkSocket::bye() {
    this->socket->disconnectFromHost();
}

// Messages are lines; TCP may deliver part of one, which stays in the socket until its '\n' comes.
void NetworkSocket::receiveData() {
    while (this->socket->canReadLine()) {
        const QByteArray line = this->socket->readLine().trimmed();
        if (line.isEmpty())
            continue;
        try {
            emit receive(NetworkData(line));
        } catch (const InvalidMessage& e) {
            emit parseError(e);
        }
    }
}

void NetworkSocket::send(NetworkData data) {
    this->socket->write(data.encode());
    this->socket->flush();
}
