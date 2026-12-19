// Server_Team_7 [port]: the course's referee server, without a window. Default port 10086.
#include <QCoreApplication>
#include <cstdio>
#include "surakartaserver.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    bool ok = true;
    const unsigned int port = args.size() > 1 ? args[1].toUInt(&ok) : 10086;
    if (!ok || port == 0 || port > 65535) {
        std::fprintf(stderr, "usage: %s [port]\n", qPrintable(QFileInfo(args[0]).fileName()));
        return 2;
    }
    SurakartaServer server(SurakartaServer::Options{});
    QObject::connect(&server, &SurakartaServer::finished, &app, &QCoreApplication::quit);
    if (!server.Listen(static_cast<quint16>(port)))
        return 1;
    return app.exec();
}
