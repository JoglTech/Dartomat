#include "core/game/Games.h"

#include <algorithm>

namespace dartomat::core {

namespace {

// Target index (0..6) and marks of a dart; index -1 if it hits nothing.
std::pair<int, int> cricketHit(const Dart &dart)
{
    switch (dart.getRing()) {
    case Ring::OuterBull:
        return { 6, 1 };
    case Ring::InnerBull:
        return { 6, 2 };
    case Ring::Miss:
        return { -1, 0 };
    default:
        break;
    }
    if (dart.getSector() < 15 || dart.getSector() > 20) {
        return { -1, 0 };
    }
    return { dart.getSector() - 15, segmentMultiplier(dart) };
}

} // namespace

GameType CricketGame::getType() const
{
    return GameType::Cricket;
}

void CricketGame::onLegStart()
{
    mRules.marks.assign(playerCount(), {});
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(0);
    }
}

ThrowOutcome CricketGame::applyDart(const Dart &dart)
{
    const auto [target, hits] = cricketHit(dart);
    if (target < 0) {
        return ThrowOutcome::Scored;
    }

    const int index = currentPlayer();
    int &marks = mRules.marks[index][target];
    const int used = std::min(hits, 3 - marks);
    marks += used;
    const int extra = hits - used;
    const int value = kNumbers[target];

    if (extra > 0) {
        const CricketMode mode = getConfig().cricketMode;
        for (int other = 0; other < playerCount(); ++other) {
            if (other == index || mRules.marks[other][target] >= 3) {
                continue;
            }
            if (mode == CricketMode::Standard) {
                player(index).setScore(player(index).getScore() + extra * value);
                break; // one open opponent is enough
            }
            if (mode == CricketMode::CutThroat) {
                player(other).setScore(player(other).getScore() + extra * value);
            }
        }
    }

    if (hasWon(index)) {
        finishLeg(index);
        return ThrowOutcome::Checkout;
    }

    // Everything closed by everyone and still no winner (possible with 3+
    // players): the score decides.
    bool allClosed = true;
    for (int i = 0; i < playerCount() && allClosed; ++i) {
        allClosed = hasClosedAll(i);
    }
    if (allClosed) {
        finishLeg(bestScoreIndex(getConfig().cricketMode != CricketMode::CutThroat));
        return ThrowOutcome::Checkout;
    }
    return ThrowOutcome::Scored;
}

bool CricketGame::hasWon(int playerIndex) const
{
    if (!hasClosedAll(playerIndex)) {
        return false;
    }
    const CricketMode mode = getConfig().cricketMode;
    if (mode == CricketMode::NoScore) {
        return true;
    }
    const int score = getPlayers()[playerIndex].getScore();
    for (int other = 0; other < playerCount(); ++other) {
        if (other == playerIndex) {
            continue;
        }
        const int otherScore = getPlayers()[other].getScore();
        if (mode == CricketMode::Standard ? otherScore > score : otherScore < score) {
            return false;
        }
    }
    return true;
}

std::string CricketGame::getScoreText(int playerIndex) const
{
    if (getConfig().cricketMode == CricketMode::NoScore) {
        int closed = 0;
        for (int target = 0; target < CricketRules::kTargets; ++target) {
            closed += getMarks(playerIndex, target) >= 3 ? 1 : 0;
        }
        return std::to_string(closed) + "/7";
    }
    return Game::getScoreText(playerIndex);
}

std::string CricketGame::getPlayerDetail(int playerIndex) const
{
    int closed = 0;
    for (int target = 0; target < CricketRules::kTargets; ++target) {
        closed += getMarks(playerIndex, target) >= 3 ? 1 : 0;
    }
    return std::to_string(closed) + " of 7 closed";
}

int CricketGame::getMarks(int playerIndex, int target) const
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(mRules.marks.size())) {
        return 0;
    }
    return mRules.marks[playerIndex][target];
}

bool CricketGame::hasClosedAll(int playerIndex) const
{
    for (int target = 0; target < CricketRules::kTargets; ++target) {
        if (getMarks(playerIndex, target) < 3) {
            return false;
        }
    }
    return true;
}

bool CricketGame::isTargetDead(int target) const
{
    for (int i = 0; i < playerCount(); ++i) {
        if (getMarks(i, target) < 3) {
            return false;
        }
    }
    return playerCount() > 0;
}

} // namespace dartomat::core
