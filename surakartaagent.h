#ifndef SURAKARTAAGENT_H
#define SURAKARTAAGENT_H

#include "surakartacore.h"

/// Picks a move for the player whose turn it is: a capture if there is one, otherwise a random
/// legal move.
class SurakartaAgent {
public:
    virtual ~SurakartaAgent() = default;
    virtual SurakartaMove CalculateMove(const SurakartaState& state);
};

#endif  // SURAKARTAAGENT_H
