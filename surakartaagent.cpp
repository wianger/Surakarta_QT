#include "surakartaagent.h"
#include <algorithm>
#include "GlobalRandomGenerator.h"

SurakartaMove SurakartaAgent::CalculateMove(const SurakartaState& state) {
    std::vector<SurakartaMove> moves = state.LegalMoves();
    if (moves.empty())  // the game is over, or nothing can move: any move ends it as illegal
        return SurakartaMove({0, 0}, {0, 0}, state.Info().current_player_);
    std::shuffle(moves.begin(), moves.end(), GlobalRandomGenerator::getInstance());
    const auto capture = std::find_if(moves.begin(), moves.end(), [&](const SurakartaMove& move) {
        return state.At(move.to) != PieceColor::NONE;
    });
    return capture != moves.end() ? *capture : moves.front();
}
