#include "networkserver.h"

NetworkServer::NetworkServer(QObject* parent)
    : QTcpServer(parent) {
    connect(this, &QTcpServer::newConnection, this, &NetworkServer::newconnection);
}

// Messages are lines; TCP may deliver part of one, which stays in the socket until its '\n' comes.
void NetworkServer::receiveData(QTcpSocket* client) {
    while (client->canReadLine()) {
        const QByteArray line = client->readLine().trimmed();
        if (line.isEmpty())
            continue;
        try {
            emit receive(client, NetworkData(line));
        } catch (const InvalidMessage& m) {
            emit parseError(m);
        }
    }
}

void NetworkServer::send(QTcpSocket* client, NetworkData data) {
    client->write(data.encode());
    client->flush();
}

void NetworkServer::removeClient(QTcpSocket* client) {
    if (clients.removeOne(client))
        emit leave(client);
}

void NetworkServer::newconnection() {
    QTcpSocket* client = this->nextPendingConnection();
    clients.append(client);
    connect(client, &QIODevice::readyRead, this, [this, client] { receiveData(client); });
    connect(client, &QAbstractSocket::disconnected, this, [this, client] { removeClient(client); });
    emit join(client);
}
