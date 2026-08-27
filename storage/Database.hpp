#pragma once

#include <string>
#include <vector>
#include <optional>
#include "../core/game/Player.hpp"
#include "../core/game/GameState.hpp"

namespace Dartomat {

struct PlayerStatistics
{
    std::string playerName;
    int totalGamesPlayed = 0;
    int totalWins = 0;
    double averageScore = 0.0;
    int highScore = 0;
    int threeDartAverage = 0;
};

struct GameRecord
{
    std::string id;
    std::vector<std::string> playerNames;
    std::string winner;
    int startingScore = 501;
    uint64_t timestamp = 0;
    int durationSeconds = 0;
};

struct AppSettings
{
    std::string defaultGameMode = "501";
    int defaultStartingScore = 501;
    bool enableSound = true;
    bool enableAnimations = true;
    std::string theme = "dark";
};

class Database
{
public:
    Database();
    ~Database();
    
    bool initialize(const std::string& databasePath);
    void close();
    bool savePlayer(const Player& player);
    std::optional<Player> loadPlayer(const std::string& name);
    std::vector<std::string> getAllPlayerNames();
    bool saveGameStatistics(const PlayerStatistics& stats);
    std::optional<PlayerStatistics> loadGameStatistics(const std::string& playerName);
    bool saveGameRecord(const GameRecord& record);
    std::vector<GameRecord> loadAllGameRecords();
    bool saveSettings(const AppSettings& settings);
    std::optional<AppSettings> loadSettings();
    
private:
    bool m_isInitialized = false;
    std::string m_databasePath;
};

} // namespace Dartomat
