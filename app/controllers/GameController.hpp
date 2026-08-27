#pragma once

#include <QObject>
#include <memory>
#include "../../core/game/GameEngine.hpp"

namespace Dartomat {

class GameController : public QObject
{
    Q_OBJECT
    
    Q_PROPERTY(int remainingScore READ remainingScore NOTIFY remainingScoreChanged)
    Q_PROPERTY(int currentTurn READ currentTurn NOTIFY turnChanged)
    Q_PROPERTY(bool gameActive READ gameActive NOTIFY gameActiveChanged)
    Q_PROPERTY(QString currentPlayerName READ currentPlayerName NOTIFY currentPlayerChanged)
    Q_PROPERTY(int playerCount READ playerCount NOTIFY playerCountChanged)
    
public:
    explicit GameController(QObject* parent = nullptr);
    
    Q_INVOKABLE void newGame(int startingScore);
    Q_INVOKABLE void addPlayer(const QString& name);
    Q_INVOKABLE void removePlayer(const QString& name);
    Q_INVOKABLE void registerDart(int value, int multiplier);
    Q_INVOKABLE void endTurn();
    
    int remainingScore() const;
    int currentTurn() const;
    bool gameActive() const;
    QString currentPlayerName() const;
    int playerCount() const;
    
signals:
    void remainingScoreChanged();
    void turnChanged();
    void gameActiveChanged();
    void currentPlayerChanged();
    void playerCountChanged();
    void gameOver(const QString& winner);
    
private:
    std::unique_ptr<GameEngine> m_engine;
};

} // namespace Dartomat
