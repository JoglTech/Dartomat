#pragma once

#include <vector>
#include "Player.hpp"
#include "Dart.hpp"

namespace Dartomat {

struct GameState
{
    int startingScore = 501;
    int currentTurn = 0;
    int currentRound = 1;
    std::vector<Player> players;
    int currentPlayerIndex = 0;
    std::vector<Dart> currentTurnDarts;
    bool isGameOver = false;
    std::string winner;
};

} // namespace Dartomat
