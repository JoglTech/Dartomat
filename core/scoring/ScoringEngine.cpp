#include "ScoringEngine.hpp"

namespace Dartomat {

ScoringEngine::ScoringEngine()
{
}

Score ScoringEngine::calculateDartScore(const Dart& dart)
{
    return Score(dart.value * dart.multiplier);
}

Score ScoringEngine::calculateTurnScore(const std::vector<Dart>& darts)
{
    int total = 0;
    for (const auto& dart : darts) {
        total += dart.score();
    }
    return Score(total);
}

bool ScoringEngine::isBust(int remainingScore, const std::vector<Dart>& darts)
{
    Score turnScore = calculateTurnScore(darts);
    return static_cast<int>(turnScore) > remainingScore;
}

bool ScoringEngine::isValidCheckout(int remainingScore, const std::vector<Dart>& darts)
{
    Score turnScore = calculateTurnScore(darts);
    return static_cast<int>(turnScore) == remainingScore;
}

} // namespace Dartomat
