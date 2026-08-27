#include "../core/game/Dart.hpp"
#include "../core/game/Player.hpp"
#include "../core/game/GameEngine.hpp"
#include "../core/scoring/ScoringEngine.hpp"
#include <iostream>

int main()
{
    std::cout << "Running Dartomat Core Tests...\n\n";
    
    Dartomat::Dart dart;
    dart.value = 20;
    dart.multiplier = 3;
    std::cout << (dart.score() == 60 ? "[PASS] " : "[FAIL] ") << "Dart::score()\n";
    
    Dartomat::Player player("Test Player");
    std::cout << (player.name == "Test Player" ? "[PASS] " : "[FAIL] ") << "Player constructor\n";
    
    Dartomat::GameEngine engine;
    engine.addPlayer("Player 1");
    engine.addPlayer("Player 2");
    std::cout << (engine.players().size() == 2 ? "[PASS] " : "[FAIL] ") << "GameEngine::addPlayer()\n";
    std::cout << (engine.currentPlayer() && engine.currentPlayer()->name == "Player 1" ? "[PASS] " : "[FAIL] ") << "GameEngine current player\n";
    
    Dartomat::Dart d1, d2;
    d1.value = 20; d1.multiplier = 3;
    d2.value = 15; d2.multiplier = 2;
    auto score = Dartomat::ScoringEngine::calculateTurnScore({d1, d2});
    std::cout << (static_cast<int>(score) == 90 ? "[PASS] " : "[FAIL] ") << "ScoringEngine::calculateTurnScore()\n";
    
    std::vector<Dartomat::Dart> bustDarts(3, d1);
    std::cout << (Dartomat::ScoringEngine::isBust(100, bustDarts) ? "[PASS] " : "[FAIL] ") << "ScoringEngine::isBust()\n";
    
    std::cout << "\nAll Dartomat Core tests completed.\n";
    return 0;
}
