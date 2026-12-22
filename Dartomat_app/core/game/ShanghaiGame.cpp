#include "core/game/Games.h"

#include <algorithm>

namespace dartomat::core {

GameType ShanghaiGame::getType() const
{
    return GameType::Shanghai;
}

int ShanghaiGame::getRoundLimit() const
{
    const int rounds = getConfig().rounds;
    return rounds > 0 ? std::clamp(rounds, 1, 20) : 7;
}

std::string ShanghaiGame::getTargetText() const
{
    return std::to_string(std::min(getRound(), getRoundLimit()));
}

void ShanghaiGame::onLegStart()
{
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(0);
    }
}

void ShanghaiGame::onTurnStart()
{
    mRules = ShanghaiRules();
}

ThrowOutcome ShanghaiGame::applyDart(const Dart &dart)
{
    const int multiplier = segmentMultiplier(dart);
    if (multiplier == 0 || dart.getSector() != getRound()) {
        return ThrowOutcome::Scored;
    }

    const int index = currentPlayer();
    player(index).setScore(player(index).getScore() + dart.getPoints());
    mRules.single = mRules.single || multiplier == 1;
    mRules.doubleHit = mRules.doubleHit || multiplier == 2;
    mRules.treble = mRules.treble || multiplier == 3;

    if (mRules.single && mRules.doubleHit && mRules.treble) {
        setTurnNote("SHANGHAI!");
        finishLeg(index);
        return ThrowOutcome::Checkout;
    }
    return ThrowOutcome::Scored;
}

void ShanghaiGame::onTurnComplete()
{
    if (isFinalTurn()) {
        finishLeg(bestScoreIndex(true));
    }
}

} // namespace dartomat::core
