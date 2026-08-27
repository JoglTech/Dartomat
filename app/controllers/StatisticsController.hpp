#pragma once

#include <QObject>
#include <memory>
#include "../../storage/Database.hpp"

namespace Dartomat {

class StatisticsController : public QObject
{
    Q_OBJECT
    
    Q_PROPERTY(int totalGames READ totalGames NOTIFY statisticsUpdated)
    Q_PROPERTY(int totalPlayers READ totalPlayers NOTIFY statisticsUpdated)
    Q_PROPERTY(double averageThreeDartAverage READ averageThreeDartAverage NOTIFY statisticsUpdated)
    
public:
    explicit StatisticsController(QObject* parent = nullptr);
    
    Q_INVOKABLE void loadStatistics();
    
    int totalGames() const;
    int totalPlayers() const;
    double averageThreeDartAverage() const;
    
signals:
    void statisticsUpdated();
    
private:
    std::unique_ptr<Database> m_database;
    int m_totalGames = 0;
    int m_totalPlayers = 0;
    double m_averageThreeDartAverage = 0.0;
};

} // namespace Dartomat
