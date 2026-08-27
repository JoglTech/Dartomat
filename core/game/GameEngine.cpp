#include "GameEngine.hpp"
#include <algorithm>

namespace Dartomat {

GameEngine::GameEngine()
{
}

void GameEngine::newGame(int startingScore)
{
    m_state = GameState{};
    m_state.startingScore = startingScore;
    m_state.isGameOver = false;
    m_state.currentTurn = 0;
    m_state.currentRound = 1;
    m_state.currentTurnDarts.clear();
    
    for (auto& player : m_state.players) {
        player.score = startingScore;
        player.dartsThrown = 0;
        player.turnDarts = 0;
    }
    
    if (!m_state.players.empty()) {
        m_state.players[0].isActive = true;
        m_state.currentPlayerIndex = 0;
    }
}

void GameEngine::addPlayer(const std::string& name)
{
    m_state.players.emplace_back(name);
    if (m_state.players.size() == 1) {
        m_state.players[0].isActive = true;
        m_state.players[0].score = m_state.startingScore;
    } else {
        m_state.players.back().score = m_state.startingScore;
    }
}

void GameEngine::removePlayer(const std::string& name)
{
    auto it = std::find_if(m_state.players.begin(), m_state.players.end(),
        [&name](const Player& p) { return p.name == name; });
    
    if (it != m_state.players.end()) {
        m_state.players.erase(it);
        
        if (m_state.currentPlayerIndex >= static_cast<int>(m_state.players.size())) {
            m_state.currentPlayerIndex = 0;
        }
        
        if (!m_state.players.empty()) {
            for (auto& p : m_state.players) {
                p.isActive = false;
            }
            m_state.players[m_state.currentPlayerIndex].isActive = true;
        }
    }
}

void GameEngine::registerDart(const Dart& dart)
{
    if (m_state.isGameOver || m_state.players.empty()) {
        return;
    }
    
    auto& current = m_state.players[m_state.currentPlayerIndex];
    current.dartsThrown++;
    current.turnDarts++;
    m_state.currentTurnDarts.push_back(dart);
}

void GameEngine::endTurn()
{
    if (m_state.isGameOver || m_state.players.empty()) {
        return;
    }
    
    auto& current = m_state.players[m_state.currentPlayerIndex];
    current.turnDarts = 0;
    current.isActive = false;
    
    m_state.currentPlayerIndex = (m_state.currentPlayerIndex + 1) % m_state.players.size();
    m_state.players[m_state.currentPlayerIndex].isActive = true;
    m_state.currentTurn++;
    
    m_state.currentTurnDarts.clear();
}

const GameState& GameEngine::state() const
{
    return m_state;
}

int GameEngine::remainingScore() const
{
    if (m_state.players.empty()) {
        return 0;
    }
    return m_state.players[m_state.currentPlayerIndex].score;
}

const Player* GameEngine::currentPlayer() const
{
    if (m_state.players.empty()) {
        return nullptr;
    }
    return &m_state.players[m_state.currentPlayerIndex];
}

bool GameEngine::isGameOver() const
{
    return m_state.isGameOver;
}

const std::vector<Player>& GameEngine::players() const
{
    return m_state.players;
}

} // namespace Dartomat
