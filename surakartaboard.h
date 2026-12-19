#ifndef SURAKARTABOARD_H
#define SURAKARTABOARD_H

#include <QGraphicsView>
#include <memory>
#include <vector>
#include "surakartapiece.h"
#include <QMouseEvent>
#include <QWidget>
#include <QPropertyAnimation>

class SurakartRow : public std::vector<std::shared_ptr<SurakartaPiece>> {
public:
    SurakartRow()
        : std::vector<std::shared_ptr<SurakartaPiece>>(BOARDSIZE) {}
};


class SurakartaBoard : public QGraphicsView, public std::vector<SurakartRow>
{
    Q_OBJECT
public:
    std::vector<QPainterPath> paths;
    QGraphicsScene *scene;
    static unsigned int selected_num;
    static SurakartaPosition from, to;

    explicit SurakartaBoard(QWidget *parent = nullptr);
protected:
    void mousePressEvent(QMouseEvent *event);
signals:
    void promt();
    void cancle();
    void move();
};

#endif // SURAKARTABOARD_H
