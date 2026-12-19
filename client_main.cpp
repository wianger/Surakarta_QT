// Client_Team_7 ip port color: plays one game with the AI and no window, for the course's tests.
#include <QCoreApplication>
#include <QTimer>
#include <cstdio>
#include "surakartaclient.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    bool ok = args.size() >= 3;
    const unsigned int port = ok ? args[2].toUInt(&ok) : 0;
    const QString color = args.size() > 3 ? args[3].toUpper() : "";
    if (!ok || port == 0 || port > 65535 || (!color.isEmpty() && color != "BLACK" && color != "WHITE")) {
        std::fprintf(stderr, "usage: %s ip port [BLACK|WHITE]\n", qPrintable(QFileInfo(args[0]).fileName()));
        return 2;
    }
    SurakartaClient client("Team_7", color);
    // Quit once the last messages (LEAVE_OP) have been written out.
    QObject::connect(&client, &SurakartaClient::finished, &app, [&app](int code) {
        QTimer::singleShot(100, &app, [&app, code] { app.exit(code); });
    });
    client.Connect(args[1], static_cast<quint16>(port));
    return app.exec();
}
