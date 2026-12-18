#ifndef SURAKARTAPIECE_H
#define SURAKARTAPIECE_H

#include <QGraphicsEllipseItem>
#include <QPainter>
#include <iostream>
#include <QGraphicsSceneMouseEvent>
#include <surakartacommon.h>

class SurakartaPiece : public QGraphicsObject
{
    Q_OBJECT
public:
    SurakartaPiece();
    SurakartaPiece(unsigned int x, unsigned int y, PieceColor color);
    SurakartaPiece(SurakartaPosition position, PieceColor color);
    void SetPosition(SurakartaPosition position);
    void SetColor(PieceColor color);
    void setSelect(bool);
    /// How the piece is drawn on top of its colour: the selected piece, or a square it can move to.
    enum class Highlight { NONE, SELECTED, TARGET };
    void SetHighlight(Highlight highlight);
    void Set(SurakartaPosition position, PieceColor color);
    SurakartaPosition GetPosition() const;
    PieceColor GetColor() const;
    bool GetSelect() const;
    friend std::ostream& operator<<(std::ostream& os, const SurakartaPiece& piece);
    QRectF boundingRect() const;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *);
    void ClearHighlight();
    QPointF CoorDinate();

private:
    SurakartaPosition position_;
    PieceColor color_;
    Highlight highlight_ = Highlight::NONE;
    unsigned int r = 180 / BOARDSIZE;
    bool is_selected;
};

#endif // SURAKARTAPIECE_H
