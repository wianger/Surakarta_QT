#ifndef SURAKARTACOMMON_H
#define SURAKARTACOMMON_H

// What the Qt side adds to the core: the protocol's defaults, drawing sizes and text.

#include <QPointF>
#include <QString>
#include "surakartacore.h"

// The board on screen: a kSceneSize square scene, its outermost lines kGap in from the edges.
inline constexpr unsigned int kSceneSize = 800;
inline constexpr unsigned int kGap = 200;

/// Distance on screen between neighbouring squares of a board_size x board_size board.
constexpr unsigned int SquareSize(unsigned int board_size) {
    return (kSceneSize - 2 * kGap) / (board_size - 1);
}

inline QPointF SquareCentre(SurakartaPosition p, unsigned int board_size) {
    return QPointF(kGap + p.x * SquareSize(board_size), kGap + p.y * SquareSize(board_size));
}
// The protocol's defaults; online games always use them (other sizes are local only).
inline constexpr unsigned int kDefaultBoardSize = 6;
inline constexpr unsigned int kDefaultCountdown = 3;  // seconds per move
inline constexpr unsigned int kDefaultMaxNoCaptureRound = 40;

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

inline QString player2str(SurakartaPlayer pl) {
    QString player;
    if (pl == PieceColor::BLACK)
        player = "BLACK";
    else if (pl == PieceColor::WHITE)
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
        case SurakartaEndReason::ILLIGAL_MOVE:
            return "ILLEGAL_MOVE";
        default:
            return "UNKNOWN";
    }
}
#endif  // SURAKARTACOMMON_H
