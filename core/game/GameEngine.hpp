#pragma once

#include "GameState.hpp"
#include "Dart.hpp"
#include <vector>
#include <string>

namespace Dartomat {

class GameEngine
{
public:
    GameEngine();
    
    void newGame(int startingScore);
    void addPlayer(const std::string& name);
    void removePlayer(const std::string& name);
    void registerDart(const Dart& dart);
    void endTurn();
    
    const GameState& state() const;
    int remainingScore() const;
    const Player* currentPlayer() const;
    bool isGameOver() const;
    const std::vector<Player>& players() const;
    
private:
    GameState m_state;
};

} // namespace Dartomat
