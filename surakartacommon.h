#ifndef SURAKARTACOMMON_H
#define SURAKARTACOMMON_H

// What the Qt side adds to the core: drawing sizes, the settings chosen at start, and text.

#include <QString>
#include "surakartacore.h"

#define SIZE 800
#define GAP_SIZE 200
// The protocol's defaults; online games always use them (other sizes are local only).
inline constexpr unsigned int kDefaultBoardSize = 6;
inline constexpr unsigned int kDefaultCountdown = 3;  // seconds per move
inline constexpr unsigned int kDefaultMaxNoCaptureRound = 40;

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

/// Off the board (and so an illegal move) for anything that is not a letter and a number.
inline SurakartaPosition StringToPosition(const QString& s) {
    bool ok = false;
    const unsigned int row = s.mid(1).toUInt(&ok);
    if (s.size() < 2 || s.at(0) < QChar('A') || s.at(0) > QChar('Z') || !ok || row == 0)
        return SurakartaPosition(-1, -1);
    return SurakartaPosition(s.at(0).unicode() - 'A', row - 1);
}

inline QString player2str(SurakartaPlayer pl)
{
    QString player;
    if(pl == PieceColor::BLACK)
        player = "BLACK";
    else if(pl == PieceColor::WHITE)
        player = "WHITE";
    else
        player = "NONE";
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
