#ifndef SURAKARTAPIECE_H
#define SURAKARTAPIECE_H

#include <QGraphicsObject>
#include <QPainter>
#include "surakartacommon.h"

/// One square of the board on screen: a black or white piece, or an empty square (drawn only
/// when highlighted).
class SurakartaPiece : public QGraphicsObject {
    Q_OBJECT
   public:
    SurakartaPiece(SurakartaPosition position, PieceColor color, unsigned int board_size);
    void SetPosition(SurakartaPosition position);
    void setSelect(bool);
    /// How the piece is drawn on top of its colour: the selected piece, or a square it can move to.
    enum class Highlight { NONE,
                           SELECTED,
                           TARGET };
    void SetHighlight(Highlight highlight);
    SurakartaPosition GetPosition() const;
    PieceColor GetColor() const;
    bool GetSelect() const;
    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override;
    void ClearHighlight();

   private:
    SurakartaPosition position_;
    PieceColor color_;
    unsigned int board_size_;
    Highlight highlight_ = Highlight::NONE;
    bool is_selected = false;
};

#endif  // SURAKARTAPIECE_H
