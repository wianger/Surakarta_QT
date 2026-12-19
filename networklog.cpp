#include "networklog.h"
#include <QDateTime>
#include <QDir>
#include <cstdio>
#include "gamerecord.h"

QString OpName(OPCODE op) {
    switch (op) {
        case OPCODE::READY_OP:
            return "READY_OP";
        case OPCODE::MOVE_OP:
            return "MOVE_OP";
        case OPCODE::RESIGN_OP:
            return "RESIGN_OP";
        case OPCODE::REJECT_OP:
            return "REJECT_OP";
        case OPCODE::LEAVE_OP:
            return "LEAVE_OP";
        case OPCODE::CHAT_OP:
            return "CHAT_OP";
        case OPCODE::END_OP:
            return "END_OP";
    }
    return QString::number(static_cast<int>(op));
}

NetworkLog::NetworkLog(const QString& role, const QString& folder)
    : file_(folder + "/log/" + role + "/" + kTeam + ".log") {
    QDir().mkpath(QFileInfo(file_).path());
    if (!file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        std::fprintf(stderr, "cannot write the log %s\n", qPrintable(QFileInfo(file_).absoluteFilePath()));
}

void NetworkLog::Line(const QString& text) {
    // Beijing time whatever the machine's time zone: UTC+8, no daylight saving.
    const QString time = QDateTime::currentDateTimeUtc().toOffsetFromUtc(8 * 3600).toString("yyyy-MM-dd HH:mm:ss.zzz");
    const QByteArray line = (time + " " + text + "\n").toUtf8();
    if (file_.isOpen()) {
        file_.write(line);
        file_.flush();
    }
    std::fputs(line.constData(), stdout);
    std::fflush(stdout);
}

void NetworkLog::Message(unsigned int step, bool sent, const QString& peer, const NetworkData& data) {
    auto field = [](const QString& s) { return s.isEmpty() ? QString("\"\"") : s; };
    Line(QString("step %1 %2 %3 %4 %5 %6 %7")
             .arg(step)
             .arg(sent ? "SEND" : "RECV", peer, OpName(data.op), field(data.data1), field(data.data2), field(data.data3)));
}

void NetworkLog::Note(const QString& text) {
    Line("# " + text);
}
