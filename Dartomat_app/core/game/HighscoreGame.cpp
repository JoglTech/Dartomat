#include "core/game/Games.h"

#include <algorithm>

namespace dartomat::core {

GameType HighscoreGame::getType() const
{
    return GameType::Highscore;
}

int HighscoreGame::getRoundLimit() const
{
    const int rounds = getConfig().rounds;
    return rounds > 0 ? std::clamp(rounds, 1, 99) : 10;
}

void HighscoreGame::onLegStart()
{
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(0);
    }
}

ThrowOutcome HighscoreGame::applyDart(const Dart &dart)
{
    Player &thrower = player(currentPlayer());
    thrower.setScore(thrower.getScore() + dart.getPoints());
    return ThrowOutcome::Scored;
}

void HighscoreGame::onTurnComplete()
{
    if (isFinalTurn()) {
        finishLeg(bestScoreIndex(true));
    }
}

} // namespace dartomat::core
