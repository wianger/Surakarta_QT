#ifndef SURAKARTACOMMON_H
#define SURAKARTACOMMON_H

// What the Qt side adds to the core: drawing sizes, the settings chosen at start, and text.

#include <QString>
#include "surakartacore.h"

#define SIZE 800
#define GAP_SIZE 200
extern unsigned int BOARDSIZE;
extern unsigned int MAX_NO_CAPTURE_ROUND;
extern unsigned int CountDown;

/**
 * @brief Protocol coordinates: a letter for x (A = 0) and a number for y counted from 1 on
 *        Black's side, e.g. A1 is Black's corner at the start. "A10" works on 10x10 boards.
 */
inline QString PositionToString(const SurakartaPosition& p) {
    return QChar(char('A' + p.x)) + QString::number(p.y + 1);
}

inline SurakartaPosition StringToPosition(const QString& s) {
    return SurakartaPosition(s.at(0).toLatin1() - 'A', s.mid(1).toUInt() - 1);
}

inline QString player2str(SurakartaPlayer pl)
{
    QString player;
    if(pl == PieceColor::BLACK)
        player = "BLACK";
    else
        player = "WHITE";
    return player;
}

inline QString endReason2String(SurakartaEndReason endReason) {
    switch (endReason) {
    case SurakartaEndReason::NONE:
        return "NONE";
    case SurakartaEndReason::STALEMATE:
        return "STALEMATE";
    case SurakartaEndReason::CHECKMATE:
        return "CHECKMATE";
    case SurakartaEndReason::TRAPPED:
        return "TRAPPED";
    case SurakartaEndReason::RESIGN:
        return "RESIGN";
    case SurakartaEndReason::TIMEOUT:
        return "TIMEOUT";
    case SurakartaEndReason:: ILLIGAL_MOVE:
        return "ILLEGAL_MOVE";
    default:
        return "UNKNOWN";
    }
}
#endif // SURAKARTACOMMON_H
