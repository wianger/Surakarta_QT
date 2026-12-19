#ifndef SURAKARTAGAME_H
#define SURAKARTAGAME_H

#include <QPainterPath>
#include <QVariantAnimation>
#include "surakartaboard.h"

/// One game in the window: the rules' state (SurakartaState) and the board widget that draws
/// it, kept in step; legal moves are animated, captures along their loop and arcs.
class SurakartaGame : public QObject {
    Q_OBJECT
   public:
    SurakartaGame(QWidget* parent, unsigned int board_size, unsigned int max_no_capture_round)
        : board_(std::make_shared<SurakartaBoard>(board_size, parent)),
          state_(board_size, max_no_capture_round),
          animation_(new QVariantAnimation(this)) {
        animation_->setStartValue(0.0);
        animation_->setEndValue(1.0);
        connect(animation_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            if (moving_)
                moving_->setPos(route_.pointAtPercent(v.toReal()) - route_.pointAtPercent(1));
        });
        connect(animation_, &QVariantAnimation::finished, this, &SurakartaGame::FinishAnimation);
    }

    /// Draws the board and the pieces of the opening position.
    void StartGame();

    /**
     * @brief Plays a move on the board: judged by the rules, shown with an animation if legal.
     * @return See SurakartaMoveResponse.
     */
    SurakartaMoveResponse Move(const SurakartaMove& move);

    /// The game as the rules see it; the board widget only draws it.
    const SurakartaState& State() const { return state_; }
    const SurakartaGameInfo& Info() const { return state_.Info(); }
    bool IsEnd() const { return state_.Info().IsEnd(); }
    /// Ends the game for a reason off the board (resignation, timeout) or as the server says.
    void End(SurakartaEndReason reason, SurakartaPlayer winner) { state_.End(reason, winner); }
    void ClearHighlights();
    /// Ends a running move animation: the piece lands on its square, a captured piece disappears.
    void FinishAnimation();
    std::shared_ptr<SurakartaBoard> board_;

   private:
    SurakartaState state_;
    /// The on-screen path through `squares`: straight between neighbours, a 3/4 circle around a
    /// corner where the loop leaves the board.
    QPainterPath RoutePath(const std::vector<SurakartaPosition>& squares) const;
    /// Shows `piece`, already on its new square, travelling along `route` to it.
    void Animate(std::shared_ptr<SurakartaPiece> piece, const QPainterPath& route);

    QVariantAnimation* animation_;
    QPainterPath route_;
    std::shared_ptr<SurakartaPiece> moving_;    // the piece being animated
    std::shared_ptr<SurakartaPiece> captured_;  // shown until the capturing piece arrives
   public:
    QString player;
};

#endif  // SURAKARTAGAME_H
