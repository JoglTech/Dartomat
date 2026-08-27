#include "StatisticsController.hpp"

namespace Dartomat {

StatisticsController::StatisticsController(QObject* parent)
    : QObject(parent)
    , m_database(std::make_unique<Database>())
{
}

void StatisticsController::loadStatistics()
{
    emit statisticsUpdated();
}

int StatisticsController::totalGames() const
{
    return m_totalGames;
}

int StatisticsController::totalPlayers() const
{
    return m_totalPlayers;
}

double StatisticsController::averageThreeDartAverage() const
{
    return m_averageThreeDartAverage;
}

} // namespace Dartomat
