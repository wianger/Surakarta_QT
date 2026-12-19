// Client_Team_7 ip port [color]: plays one game with the AI and no window, for the course's tests.
#include <QCoreApplication>
#include <QFileInfo>
#include <QTimer>
#include <cstdio>
#include "onlinesession.h"
#include "surakartaagent.h"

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
    OnlineSession session;
    SurakartaAgent agent(std::chrono::milliseconds(90));  // the course's tests: at most 0.1 s a move
    const auto play = [&] {
        if (session.MyTurn())
            session.Play(agent.CalculateMove(*session.State()));
    };
    // Quit a moment later, once the last message (LEAVE_OP) is out.
    const auto quit = [&app](int code) { QTimer::singleShot(100, &app, [&app, code] { app.exit(code); }); };
    QObject::connect(&session, &OnlineSession::started, &app, play);
    QObject::connect(&session, &OnlineSession::moved, &app, [&](const SurakartaMove&, bool mine) {
        if (!mine)
            play();
    });
    QObject::connect(&session, &OnlineSession::ended, &app, [&] {
        session.Leave();
        quit(0);
    });
    QObject::connect(&session, &OnlineSession::rejected, &app, [&] {
        session.Leave();
        quit(1);
    });
    QObject::connect(&session, &OnlineSession::failed, &app, [&] { quit(1); });
    session.Connect(args[1], static_cast<quint16>(port), "Team_7", color);
    return app.exec();
}
