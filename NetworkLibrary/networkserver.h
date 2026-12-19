#ifndef NETWORKSERVER_H
#define NETWORKSERVER_H

#include <QtNetwork>
#include "networkdata.h"

class NetworkServer : public QTcpServer {
    Q_OBJECT
   public:
    explicit NetworkServer(QObject* parent = nullptr);

    void send(QTcpSocket* client, NetworkData data);

   signals:
    void receive(QTcpSocket* client, NetworkData data);
    void parseError(const InvalidMessage&);
    void join(QTcpSocket*);
    void leave(QTcpSocket*);

   private:
    void receiveData(QTcpSocket* client);
    void removeClient(QTcpSocket* client);
    void newconnection();

    QList<QTcpSocket*> clients;
};

#endif  // NETWORKSERVER_H
