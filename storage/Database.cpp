#include "Database.hpp"

namespace Dartomat {

Database::Database()
{
}

Database::~Database()
{
    close();
}

bool Database::initialize(const std::string& databasePath)
{
    m_databasePath = databasePath;
    m_isInitialized = true;
    return true;
}

void Database::close()
{
    m_isInitialized = false;
}

bool Database::savePlayer(const Player& player)
{
    return false;
}

std::optional<Player> Database::loadPlayer(const std::string& name)
{
    return std::nullopt;
}

std::vector<std::string> Database::getAllPlayerNames()
{
    return {};
}

bool Database::saveGameStatistics(const PlayerStatistics& stats)
{
    return false;
}

std::optional<PlayerStatistics> Database::loadGameStatistics(const std::string& playerName)
{
    return std::nullopt;
}

bool Database::saveGameRecord(const GameRecord& record)
{
    return false;
}

std::vector<GameRecord> Database::loadAllGameRecords()
{
    return {};
}

bool Database::saveSettings(const AppSettings& settings)
{
    return false;
}

std::optional<AppSettings> Database::loadSettings()
{
    return std::nullopt;
}

} // namespace Dartomat
