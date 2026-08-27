#pragma once

#include <string>

namespace Dartomat {

struct Player
{
    std::string name;
    int score = 0;
    int dartsThrown = 0;
    int turnDarts = 0;
    bool isActive = false;
    
    Player() = default;
    explicit Player(const std::string& name);
};

} // namespace Dartomat
