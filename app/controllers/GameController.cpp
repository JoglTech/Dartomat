#include "GameController.hpp"

namespace Dartomat {

GameController::GameController(QObject* parent)
    : QObject(parent)
    , m_engine(std::make_unique<GameEngine>())
{
}

void GameController::newGame(int startingScore)
{
    m_engine->newGame(startingScore);
    emit remainingScoreChanged();
    emit turnChanged();
    emit gameActiveChanged();
    emit currentPlayerChanged();
    emit playerCountChanged();
}

void GameController::addPlayer(const QString& name)
{
    m_engine->addPlayer(name.toStdString());
    emit playerCountChanged();
    if (m_engine->players().size() == 1) {
        emit currentPlayerChanged();
    }
}

void GameController::removePlayer(const QString& name)
{
    m_engine->removePlayer(name.toStdString());
    emit playerCountChanged();
    emit currentPlayerChanged();
}

void GameController::registerDart(int value, int multiplier)
{
    Dart dart;
    dart.value = value;
    dart.multiplier = multiplier;
    m_engine->registerDart(dart);
    emit remainingScoreChanged();
}

void GameController::endTurn()
{
    m_engine->endTurn();
    emit remainingScoreChanged();
    emit turnChanged();
    emit currentPlayerChanged();
}

int GameController::remainingScore() const
{
    return m_engine->remainingScore();
}

int GameController::currentTurn() const
{
    return m_engine->state().currentTurn;
}

bool GameController::gameActive() const
{
    return m_engine->players().size() > 0;
}

QString GameController::currentPlayerName() const
{
    const auto* player = m_engine->currentPlayer();
    if (player) {
        return QString::fromStdString(player->name);
    }
    return QString();
}

int GameController::playerCount() const
{
    return static_cast<int>(m_engine->players().size());
}

} // namespace Dartomat
