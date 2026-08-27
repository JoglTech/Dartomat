#pragma once

#include "Score.hpp"
#include "../game/Dart.hpp"
#include <vector>

namespace Dartomat {

class ScoringEngine
{
public:
    ScoringEngine();
    
    static Score calculateDartScore(const Dart& dart);
    static Score calculateTurnScore(const std::vector<Dart>& darts);
    static bool isBust(int remainingScore, const std::vector<Dart>& darts);
    static bool isValidCheckout(int remainingScore, const std::vector<Dart>& darts);
};

} // namespace Dartomat
