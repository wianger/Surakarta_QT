// The course's test script, with the built programs: Server_Team_7, then a BLACK and a WHITE
// Client_Team_7, each in its own folder; the three records must be the same, and every program
// must exit by itself.
#include <QDir>
#include <QProcess>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>

class TestPrograms : public QObject {
    Q_OBJECT
   private slots:
    void games() {
        for (int g = 0; g < 5; g++) {
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            for (const char* sub : {"s", "b", "w"})
                QDir(dir.path()).mkdir(sub);
            QProcess server, black, white;
            server.setWorkingDirectory(dir.filePath("s"));
            black.setWorkingDirectory(dir.filePath("b"));
            white.setWorkingDirectory(dir.filePath("w"));
            QString port;
            {
                QTcpServer probe;  // a free port, released for the server
                QVERIFY(probe.listen(QHostAddress::LocalHost));
                port = QString::number(probe.serverPort());
            }
            server.start(SERVER_EXE, {port});
            QVERIFY(server.waitForStarted());
            QTest::qWait(300);  // listening
            black.start(CLIENT_EXE, {"127.0.0.1", port, "BLACK"});
            white.start(CLIENT_EXE, {"127.0.0.1", port, "WHITE"});
            for (QProcess* p : {&black, &white, &server}) {
                QVERIFY2(p->waitForFinished(60000), "a program did not exit");
                QCOMPARE(p->exitCode(), 0);
            }
            auto read = [&](const QString& path) {
                QFile f(dir.filePath(path));
                return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
            };
            const QString record = read("s/record/server/Team_7.txt");
            QVERIFY(QRegularExpression("^([A-F][1-6]-[A-F][1-6] )+[SCRTI]#$").match(record).hasMatch());
            QCOMPARE(read("b/record/client/Team_7.txt"), record);
            QCOMPARE(read("w/record/client/Team_7.txt"), record);
            QVERIFY(!read("s/log/server/Team_7.log").isEmpty());
        }
    }
};

QTEST_GUILESS_MAIN(TestPrograms)
#include "tst_programs.moc"
