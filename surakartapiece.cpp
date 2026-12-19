#include "surakartapiece.h"

SurakartaPiece::SurakartaPiece(SurakartaPosition position, PieceColor color, unsigned int board_size)
    : position_(position), color_(color), board_size_(board_size) {}

void SurakartaPiece::SetPosition(SurakartaPosition position) {
    position_ = position;
    prepareGeometryChange();
}

void SurakartaPiece::setSelect(bool t) {
    is_selected = t;
}

void SurakartaPiece::SetHighlight(Highlight highlight) {
    highlight_ = highlight;
}

SurakartaPosition SurakartaPiece::GetPosition() const {
    return position_;
}

PieceColor SurakartaPiece::GetColor() const {
    return color_;
}

bool SurakartaPiece::GetSelect() const {
    return is_selected;
}

QRectF SurakartaPiece::boundingRect() const {
    const qreal r = 180.0 / board_size_;  // the piece's radius
    const QPointF centre = SquareCentre(position_, board_size_);
    return QRectF(centre.x() - r, centre.y() - r, 2 * r, 2 * r);
}

void SurakartaPiece::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) {
    if (highlight_ == Highlight::SELECTED)
        painter->setBrush(Qt::lightGray);
    else if (highlight_ == Highlight::TARGET)
        painter->setBrush(Qt::yellow);
    else if (color_ == PieceColor::WHITE)
        painter->setBrush(Qt::white);
    else if (color_ == PieceColor::BLACK)
        painter->setBrush(Qt::black);
    else
        return;  // an empty square
    painter->drawEllipse(boundingRect());
}

void SurakartaPiece::ClearHighlight() {
    highlight_ = Highlight::NONE;
}
