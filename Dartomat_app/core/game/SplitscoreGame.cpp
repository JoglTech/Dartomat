#include "core/game/Games.h"

namespace dartomat::core {

namespace {

constexpr int kRounds = 9;

} // namespace

GameType SplitscoreGame::getType() const
{
    return GameType::Splitscore;
}

int SplitscoreGame::getRoundLimit() const
{
    return kRounds;
}

bool SplitscoreGame::isOnTarget(int round, const Dart &dart)
{
    const Ring ring = dart.getRing();
    switch (round) {
    case 3:
        return ring == Ring::Double || ring == Ring::InnerBull;
    case 6:
        return ring == Ring::Treble;
    case 9:
        return ring == Ring::OuterBull || ring == Ring::InnerBull;
    default:
        break;
    }
    static constexpr int kNumberTargets[] = { 0, 15, 16, 0, 17, 18, 0, 19, 20 };
    if (round < 1 || round > 8) {
        return false;
    }
    return segmentMultiplier(dart) > 0 && dart.getSector() == kNumberTargets[round];
}

std::string SplitscoreGame::targetName(int round)
{
    switch (round) {
    case 1:
        return "15";
    case 2:
        return "16";
    case 3:
        return "Any double";
    case 4:
        return "17";
    case 5:
        return "18";
    case 6:
        return "Any treble";
    case 7:
        return "19";
    case 8:
        return "20";
    case 9:
        return "Bull";
    default:
        return {};
    }
}

std::string SplitscoreGame::getTargetText() const
{
    return targetName(getRound());
}

void SplitscoreGame::onLegStart()
{
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(kStartScore);
    }
}

void SplitscoreGame::onTurnStart()
{
    mRules.hit = false;
}

ThrowOutcome SplitscoreGame::applyDart(const Dart &dart)
{
    if (isOnTarget(getRound(), dart)) {
        Player &thrower = player(currentPlayer());
        thrower.setScore(thrower.getScore() + dart.getPoints());
        mRules.hit = true;
    }
    return ThrowOutcome::Scored;
}

void SplitscoreGame::onTurnComplete()
{
    if (!mRules.hit) {
        Player &thrower = player(currentPlayer());
        thrower.setScore(thrower.getScore() / 2);
        setTurnNote("HALVED");
    }
    if (isFinalTurn()) {
        finishLeg(bestScoreIndex(true));
    }
}

} // namespace dartomat::core
