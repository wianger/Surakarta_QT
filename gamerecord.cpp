#include "gamerecord.h"
#include <QDir>
#include "surakartacommon.h"

GameRecord::GameRecord(const QString& role, const QString& folder)
    : file_(folder + "/record/" + role + "/" + kTeam + ".txt") {}

bool GameRecord::Start() {
    file_.close();
    QDir().mkpath(QFileInfo(file_).path());
    return file_.open(QIODevice::WriteOnly | QIODevice::Truncate);
}

namespace {

QString Square(const QString& text) {
    const SurakartaPosition p = StringToPosition(text);
    return p.x < 26 ? PositionToString(p) : QString("?");  // off the board, if far, still a square
}

}  // namespace

void GameRecord::Add(const QString& from, const QString& to) {
    if (!file_.isOpen())
        return;
    file_.write((Square(from) + "-" + Square(to) + " ").toUtf8());
    file_.flush();
}

void GameRecord::Finish(SurakartaEndReason reason) {
    if (!file_.isOpen())
        return;
    file_.write(QByteArray(1, EndReasonLetter(reason)) + "#");
    file_.close();
}

std::vector<SurakartaMove> RecordMoves(const QString& text) {
    std::vector<SurakartaMove> moves;
    for (const QString& token : text.split(' ', Qt::SkipEmptyParts)) {
        const QStringList ends = token.split('-');
        if (ends.size() != 2)  // the closing "S#"
            continue;
        const SurakartaPlayer player = moves.size() % 2 ? SurakartaPlayer::WHITE : SurakartaPlayer::BLACK;
        moves.emplace_back(StringToPosition(ends[0]), StringToPosition(ends[1]), player);
    }
    return moves;
}
