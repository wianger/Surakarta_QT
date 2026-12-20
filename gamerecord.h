#ifndef GAMERECORD_H
#define GAMERECORD_H

#include <QFile>
#include <QString>
#include "surakartacore.h"

inline constexpr const char* kTeam = "Team_7";  // names the record and log files

/// A game record in the course's format, "A1-B2 C2-D2 S#": each move as the protocol's squares,
/// then the end reason's letter and "#". Written as the game goes, so a crash leaves the moves.
class GameRecord {
   public:
    /// `role` is "client" or "server": the file is <folder>/record/<role>/Team_7.txt.
    explicit GameRecord(const QString& role, const QString& folder = ".");
    QString FileName() const { return file_.fileName(); }
    /// Empties the file for a new game; false if it cannot be written.
    bool Start();
    /// A move as sent: squares in the standard form ("A01" as A1), "?" for one that is not a
    /// square at all (a space or "-" in it would break the record).
    void Add(const QString& from, const QString& to);
    /// Ends the record and closes it; nothing happens if no game is being recorded.
    void Finish(SurakartaEndReason reason);
    /// Closes the file as it is, without an ending (a game that did not finish).
    void Close() { file_.close(); }

   private:
    QFile file_;
};

/// The moves of a record ("A1-B2 C2-D2 S#"), Black first; the ending is not a move.
std::vector<SurakartaMove> RecordMoves(const QString& text);

#endif  // GAMERECORD_H
