#include "surakartaboard.h"

SurakartaBoard::SurakartaBoard(unsigned int board_size, QWidget *parent)
    : QGraphicsView{parent}, vector(board_size, std::vector<std::shared_ptr<SurakartaPiece>>(board_size)) {
    scene = new QGraphicsScene(0, 0, kSceneSize, kSceneSize, this);
    setScene(scene);
}

void SurakartaBoard::mousePressEvent(QMouseEvent *event)
{
    QPointF pos = mapToScene(event->pos());
    QGraphicsItem* piece = itemAt(pos.x(), pos.y());
    SurakartaPiece *surakartaPiece = dynamic_cast<SurakartaPiece*>(piece);
    if(surakartaPiece){
        if(!selected_num) {
            surakartaPiece->SetHighlight(SurakartaPiece::Highlight::SELECTED);
            surakartaPiece->setSelect(true);
            from = surakartaPiece->GetPosition();
            selected_num ++;
            emit promt();
            scene->update();
        }
        else if(selected_num == 1){
            if(surakartaPiece->GetSelect()) {
                surakartaPiece->ClearHighlight();
                surakartaPiece->setSelect(false);
                from = SurakartaPosition(-1, -1);
                selected_num --;
                emit cancle();
                scene->update();
            }
            else{
                surakartaPiece->setSelect(true);
                to = surakartaPiece->GetPosition();
                selected_num ++;
                emit move();
                scene->update();
            }
        }
    }
    QGraphicsView::mousePressEvent(event);
}
