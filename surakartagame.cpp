#include "surakartagame.h"
#include <fstream>
#include <iostream>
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

void SurakartaGame::StartGame(std::string file_name) {
    if (file_name.empty()) {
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
                if (y < 2) {
                    (*board_)[x][y] = std::make_shared<SurakartaPiece>(x, y, PieceColor::BLACK);
                    board_->scene->addItem((*board_)[x][y].get());
                } else if (y >= BOARDSIZE - 2) {
                    (*board_)[x][y] = std::make_shared<SurakartaPiece>(x, y, PieceColor::WHITE);
                    board_->scene->addItem((*board_)[x][y].get());
                } else {
                    (*board_)[x][y] = std::make_shared<SurakartaPiece>(x, y, PieceColor::NONE);
                    board_->scene->addItem((*board_)[x][y].get());
                }
            }
        }
        game_info_->Reset();
    } else {
        std::ifstream fin(file_name);
        fin >> (*board_);
        fin >> (*game_info_);
        fin.close();
    }
    rule_manager_->OnUpdateBoard();
}

void SurakartaGame::SaveGame(std::string file_name) {
    std::ofstream fout(file_name);
    if(fout.is_open()){
        fout<<"tnnd"<<std::endl;
        fout << (*board_);
        fout << (*game_info_);
        fout.close();
    }
}

void SurakartaGame::UpdateGameInfo(SurakartaIllegalMoveReason move_reason, SurakartaEndReason end_reason, SurakartaPlayer winner) {
    if (move_reason == SurakartaIllegalMoveReason::LEGAL_CAPTURE_MOVE) {
        game_info_->last_captured_round_ = game_info_->num_round_;
    }
    if (!IsEndReason(end_reason)) {
        game_info_->current_player_ = ReverseColor(game_info_->current_player_);
        game_info_->num_round_++;
    } else {
        game_info_->end_reason_ = end_reason;
        game_info_->winner_ = winner;
    }
}

namespace {

// Screen centre of a square.
QPointF Centre(SurakartaPosition p) {
    const unsigned int square = (SIZE - 2 * GAP_SIZE) / (BOARDSIZE - 1);
    return QPointF(GAP_SIZE + p.x * square, GAP_SIZE + p.y * square);
}

// Square k of loop `ring`: four lines of BOARDSIZE squares, an arc between consecutive lines
// (the same order as the rules' loops).
SurakartaPosition LoopSquare(unsigned int ring, unsigned int k) {
    const unsigned int n = BOARDSIZE, far = n - 1 - ring, j = k % n;
    switch (k / n) {
    case 0:
        return {ring, j};
    case 1:
        return {j, far};
    case 2:
        return {far, n - 1 - j};
    default:
        return {n - 1 - j, ring};
    }
}

}  // namespace

std::vector<SurakartaPosition> SurakartaGame::CaptureRoute(SurakartaPosition from, SurakartaPosition to) const {
    const unsigned int n = BOARDSIZE, len = 4 * n;
    const PieceColor own = (*board_)[from.x][from.y]->GetColor();
    for (unsigned int ring = 1; ring < n / 2; ring++) {
        for (unsigned int start = 0; start < len; start++) {
            if (LoopSquare(ring, start) != from)
                continue;
            for (const unsigned int step : {1u, len - 1}) {
                std::vector<SurakartaPosition> route{from};
                bool arc = false;
                for (unsigned int i = start, moved = 0; moved < len; moved++) {
                    if (step == 1 ? i % n == n - 1 : i % n == 0)
                        arc = true;
                    i = (i + step) % len;
                    const SurakartaPosition p = LoopSquare(ring, i);
                    route.push_back(p);
                    if (p == from)  // the moving piece has left its square
                        continue;
                    const PieceColor color = (*board_)[p.x][p.y]->GetColor();
                    if (color == PieceColor::NONE)
                        continue;
                    if (arc && color != own && p == to)
                        return route;
                    break;
                }
            }
        }
    }
    return {};
}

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

SurakartaMoveResponse SurakartaGame::Move(const SurakartaMove& move, bool is_ai) {
    (void)is_ai;
    FinishAnimation();  // a move made during an animation: show the previous one at its end
    ClearHighlights();
    (*board_)[move.from.x][move.from.y]->setSelect(false);
    (*board_)[move.to.x][move.to.y]->setSelect(false);
    SurakartaBoard::selected_num = 0;
    SurakartaIllegalMoveReason move_reason = rule_manager_->JudgeMove(move);
    auto [end_reason, winner] = rule_manager_->JudgeEnd(move_reason);
    // The route must be found on the board before the move.
    const std::vector<SurakartaPosition> route = move_reason == SurakartaIllegalMoveReason::LEGAL_CAPTURE_MOVE
                                                     ? CaptureRoute(move.from, move.to)
                                                     : std::vector<SurakartaPosition>{move.from, move.to};
    UpdateGameInfo(move_reason, end_reason, winner);
    if (move_reason == SurakartaIllegalMoveReason::LEGAL_NON_CAPTURE_MOVE) {
        std::swap((*board_)[move.to.x][move.to.y], (*board_)[move.from.x][move.from.y]);
        (*board_)[move.to.x][move.to.y]->SetPosition(move.to);
        (*board_)[move.from.x][move.from.y]->SetPosition(move.from);
    } else if (move_reason == SurakartaIllegalMoveReason::LEGAL_CAPTURE_MOVE) {
        captured_ = (*board_)[move.to.x][move.to.y];  // stays on the scene until the mover arrives
        (*board_)[move.to.x][move.to.y] = (*board_)[move.from.x][move.from.y];
        (*board_)[move.to.x][move.to.y]->SetPosition(move.to);
        (*board_)[move.from.x][move.from.y] = std::make_shared<SurakartaPiece>(move.from.x, move.from.y, PieceColor::NONE);
        board_->scene->addItem((*board_)[move.from.x][move.from.y].get());
    }
    if (IsLegalMoveReason(move_reason) && route.size() >= 2)
        Animate((*board_)[move.to.x][move.to.y], RoutePath(route));
    rule_manager_->OnUpdateBoard();

    SurakartaMoveResponse response(move_reason, end_reason, winner);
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

