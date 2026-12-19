#include "surakartagame.h"
#include <algorithm>
#include <cmath>
#include <QLineF>

QPainterPath DrawLine(unsigned int SQUARE_SIZE, unsigned int var)
{
    QRectF rect(GAP_SIZE, GAP_SIZE, SIZE - GAP_SIZE * 2, SIZE - GAP_SIZE * 2);
    QPainterPath path;
    path.moveTo(QPointF(GAP_SIZE + SQUARE_SIZE * var, GAP_SIZE));
    path.lineTo(QPointF(GAP_SIZE + SQUARE_SIZE * var, SIZE - GAP_SIZE));
    rect.setRect(GAP_SIZE - SQUARE_SIZE * var, SIZE - GAP_SIZE - SQUARE_SIZE * var, SQUARE_SIZE * var * 2, SQUARE_SIZE * var * 2);
    path.arcTo(rect, 0, -270);
    path.arcMoveTo(rect, 90);
    path.lineTo(SIZE - GAP_SIZE, SIZE - GAP_SIZE - SQUARE_SIZE * var);
    rect.setRect(SIZE - GAP_SIZE - SQUARE_SIZE * var, SIZE - GAP_SIZE - SQUARE_SIZE * var, SQUARE_SIZE * var * 2, SQUARE_SIZE * var * 2);
    path.arcTo(rect, 90, -270);
    path.arcMoveTo(rect, 180);
    path.lineTo(SIZE - GAP_SIZE - SQUARE_SIZE * var, GAP_SIZE);
    rect.setRect(SIZE - GAP_SIZE - SQUARE_SIZE * var, GAP_SIZE - SQUARE_SIZE * var, SQUARE_SIZE * var * 2, SQUARE_SIZE * var * 2);
    path.arcTo(rect, 180, -270);
    path.arcMoveTo(rect, 270);
    path.lineTo(GAP_SIZE, GAP_SIZE + SQUARE_SIZE * var);
    rect.setRect(GAP_SIZE - SQUARE_SIZE * var, GAP_SIZE - SQUARE_SIZE * var, SQUARE_SIZE * var * 2, SQUARE_SIZE * var * 2);
    path.arcTo(rect, -90, -270);
    return path;
}

void SurakartaGame::StartGame() {
    QPen pen;
    pen.setWidth(2);
    QBrush brush;
    brush.setColor(Qt::white);
    QRectF rect(GAP_SIZE, GAP_SIZE, SIZE - GAP_SIZE * 2, SIZE - GAP_SIZE * 2);
    board_->scene->addRect(rect, pen, brush);
    unsigned int SQUARE_SIZE = (SIZE - 2 * GAP_SIZE) / (BOARDSIZE - 1);
    for (unsigned int var = 1; var < BOARDSIZE / 2; ++var) {
        QPainterPath path = DrawLine(SQUARE_SIZE, var);
        board_->scene->addPath(path);
        board_->paths.push_back(path);
    }
    for (unsigned int y = 0; y < BOARDSIZE; y++) {
        for (unsigned int x = 0; x < BOARDSIZE; x++) {
            (*board_)[x][y] = std::make_shared<SurakartaPiece>(x, y, state_.At({x, y}));
            board_->scene->addItem((*board_)[x][y].get());
        }
    }
}

namespace {

// Screen centre of a square.
QPointF Centre(SurakartaPosition p) {
    const unsigned int square = (SIZE - 2 * GAP_SIZE) / (BOARDSIZE - 1);
    return QPointF(GAP_SIZE + p.x * square, GAP_SIZE + p.y * square);
}

}  // namespace

QPainterPath SurakartaGame::RoutePath(const std::vector<SurakartaPosition>& squares) const {
    QPainterPath path(Centre(squares.front()));
    for (std::size_t k = 1; k < squares.size(); k++) {
        const SurakartaPosition a = squares[k - 1], b = squares[k];
        const int dx = int(a.x) - int(b.x), dy = int(a.y) - int(b.y);
        if (dx * dx + dy * dy == 1) {  // neighbours on a line
            path.lineTo(Centre(b));
            continue;
        }
        // Around a corner: both ends are `ring` squares from the corner they share; the arc is
        // the 3/4 circle about it that stays outside the board.
        const unsigned int n = BOARDSIZE;
        const SurakartaPosition corner((a.x == 0 || b.x == 0) ? 0 : n - 1, (a.y == 0 || b.y == 0) ? 0 : n - 1);
        const QPointF c = Centre(corner), pa = Centre(a), pb = Centre(b);
        const qreal r = QLineF(c, pa).length();
        const QRectF box(c.x() - r, c.y() - r, 2 * r, 2 * r);
        const qreal start = QLineF(c, pa).angle();  // Qt angles: degrees, counter-clockwise
        QPainterPath arc(pa);
        arc.arcTo(box, start, 270);
        const qreal sweep = QLineF(arc.currentPosition(), pb).length() < 1 ? 270 : -270;
        path.arcTo(box, start, sweep);
    }
    return path;
}

void SurakartaGame::Animate(std::shared_ptr<SurakartaPiece> piece, const QPainterPath& route) {
    moving_ = std::move(piece);
    route_ = route;
    moving_->setPos(route_.pointAtPercent(0) - route_.pointAtPercent(1));
    moving_->setZValue(1);  // above the other pieces while travelling
    animation_->setDuration(std::clamp(int(route_.length() * 2), 250, 1500));
    animation_->start();
}

SurakartaMoveResponse SurakartaGame::Move(const SurakartaMove& move) {
    FinishAnimation();  // a move made during an animation: show the previous one at its end
    ClearHighlights();
    if (state_.IsInside(move.from))
        (*board_)[move.from.x][move.from.y]->setSelect(false);
    if (state_.IsInside(move.to))
        (*board_)[move.to.x][move.to.y]->setSelect(false);
    SurakartaBoard::selected_num = 0;
    // The route must be found on the board before the move.
    const std::vector<SurakartaPosition> capture = state_.CaptureRoute(move.from, move.to);
    const SurakartaMoveResponse response = state_.Move(move);
    if (response.move_reason_ == SurakartaIllegalMoveReason::LEGAL_NON_CAPTURE_MOVE) {
        std::swap((*board_)[move.to.x][move.to.y], (*board_)[move.from.x][move.from.y]);
        (*board_)[move.to.x][move.to.y]->SetPosition(move.to);
        (*board_)[move.from.x][move.from.y]->SetPosition(move.from);
        Animate((*board_)[move.to.x][move.to.y], RoutePath({move.from, move.to}));
    } else if (response.move_reason_ == SurakartaIllegalMoveReason::LEGAL_CAPTURE_MOVE) {
        captured_ = (*board_)[move.to.x][move.to.y];  // stays on the scene until the mover arrives
        (*board_)[move.to.x][move.to.y] = (*board_)[move.from.x][move.from.y];
        (*board_)[move.to.x][move.to.y]->SetPosition(move.to);
        (*board_)[move.from.x][move.from.y] = std::make_shared<SurakartaPiece>(move.from.x, move.from.y, PieceColor::NONE);
        board_->scene->addItem((*board_)[move.from.x][move.from.y].get());
        Animate((*board_)[move.to.x][move.to.y], RoutePath(capture));
    }
    return response;
}

void SurakartaGame::FinishAnimation()
{
    animation_->stop();
    if (moving_) {
        moving_->setPos(0, 0);
        moving_->setZValue(0);
        moving_.reset();
    }
    captured_.reset();  // the captured piece leaves the scene with its last owner
}

void SurakartaGame::ClearHighlights()
{
    for (unsigned int i = 0; i < BOARDSIZE; ++i) {
        for (unsigned int j = 0; j < BOARDSIZE; ++j) {
            (*board_)[i][j]->ClearHighlight();
            board_->scene->update();
        }
    }
}

