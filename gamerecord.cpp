#include "gamerecord.h"
#include <QDir>

GameRecord::GameRecord(const QString& role)
    : file_("record/" + role + "/" + kTeam + ".txt") {}

bool GameRecord::Start() {
    file_.close();
    QDir().mkpath(QFileInfo(file_).path());
    return file_.open(QIODevice::WriteOnly | QIODevice::Truncate);
}

void GameRecord::Add(const QString& from, const QString& to) {
    if (!file_.isOpen())
        return;
    file_.write((from + "-" + to + " ").toUtf8());
    file_.flush();
}

void GameRecord::Finish(SurakartaEndReason reason) {
    if (!file_.isOpen())
        return;
    file_.write(QByteArray(1, EndReasonLetter(reason)) + "#");
    file_.close();
}
