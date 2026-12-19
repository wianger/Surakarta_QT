#ifndef SURAKARTABOARD_H
#define SURAKARTABOARD_H

#include <QGraphicsView>
#include <QMouseEvent>
#include <memory>
#include <vector>
#include "surakartapiece.h"

/// The board widget: the scene with its lines, and the piece item on each square, [x][y].
/// Clicking selects a piece (promt), clicks it again to cancel (cancle) or picks a target (move).
class SurakartaBoard : public QGraphicsView, public std::vector<std::vector<std::shared_ptr<SurakartaPiece>>> {
    Q_OBJECT
   public:
    QGraphicsScene* scene;
    unsigned int selected_num = 0;  // squares clicked so far for this move
    SurakartaPosition from{-1u, -1u}, to{-1u, -1u};

    explicit SurakartaBoard(unsigned int board_size, QWidget* parent = nullptr);

   protected:
    void mousePressEvent(QMouseEvent* event) override;
   signals:
    void promt();
    void cancle();
    void move();
};

#endif  // SURAKARTABOARD_H
