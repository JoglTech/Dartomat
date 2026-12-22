#include "core/game/Games.h"

#include <algorithm>

namespace dartomat::core {

namespace {

constexpr int kNumbers = 20;
constexpr int kBull = 25;

} // namespace

GameType AroundTheClockGame::getType() const
{
    return GameType::AroundTheClock;
}

int AroundTheClockGame::getTargetCount() const
{
    return getConfig().aroundTheClockBull ? kNumbers + 1 : kNumbers;
}

int AroundTheClockGame::getNextTarget(int playerIndex) const
{
    const int done = mRules.progress[playerIndex];
    if (done >= getTargetCount()) {
        return 0;
    }
    return done < kNumbers ? done + 1 : kBull;
}

void AroundTheClockGame::onLegStart()
{
    mRules.progress.assign(playerCount(), 0);
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(0);
    }
}

ThrowOutcome AroundTheClockGame::applyDart(const Dart &dart)
{
    const int index = currentPlayer();
    const int target = getNextTarget(index);
    const AroundTheClockMode mode = getConfig().aroundTheClockMode;
    const Ring ring = dart.getRing();

    int steps = 0;
    if (target == kBull) {
        switch (mode) {
        case AroundTheClockMode::Any:
        case AroundTheClockMode::Fast:
            steps = (ring == Ring::OuterBull || ring == Ring::InnerBull) ? 1 : 0;
            break;
        case AroundTheClockMode::Singles:
            steps = ring == Ring::OuterBull ? 1 : 0;
            break;
        case AroundTheClockMode::Doubles:
        case AroundTheClockMode::Trebles:
            steps = ring == Ring::InnerBull ? 1 : 0;
            break;
        }
    } else if (dart.getSector() == target) {
        switch (mode) {
        case AroundTheClockMode::Any:
            steps = segmentMultiplier(dart) > 0 ? 1 : 0;
            break;
        case AroundTheClockMode::Fast:
            steps = segmentMultiplier(dart);
            break;
        case AroundTheClockMode::Singles:
            steps = ring == Ring::Single ? 1 : 0;
            break;
        case AroundTheClockMode::Doubles:
            steps = ring == Ring::Double ? 1 : 0;
            break;
        case AroundTheClockMode::Trebles:
            steps = ring == Ring::Treble ? 1 : 0;
            break;
        }
    }
    if (steps == 0) {
        return ThrowOutcome::Scored;
    }

    int &done = mRules.progress[index];
    int reached = done + steps;
    if (done < kNumbers) {
        reached = std::min(reached, kNumbers); // a fast treble can't skip the bull
    }
    done = std::min(reached, getTargetCount());
    player(index).setScore(done);

    if (done >= getTargetCount()) {
        finishLeg(index);
        return ThrowOutcome::Checkout;
    }
    return ThrowOutcome::Scored;
}

std::string AroundTheClockGame::getScoreText(int playerIndex) const
{
    const int target = getNextTarget(playerIndex);
    if (target == 0) {
        return "Done";
    }
    return target == kBull ? "Bull" : std::to_string(target);
}

std::string AroundTheClockGame::getPlayerDetail(int playerIndex) const
{
    return std::to_string(mRules.progress[playerIndex]) + "/" + std::to_string(getTargetCount());
}

std::string AroundTheClockGame::getTargetText() const
{
    if (mRules.progress.empty()) {
        return {};
    }
    const int target = getNextTarget(currentPlayer());
    if (target == 0) {
        return {};
    }
    const AroundTheClockMode mode = getConfig().aroundTheClockMode;
    if (target == kBull) {
        switch (mode) {
        case AroundTheClockMode::Singles:
            return "Outer bull";
        case AroundTheClockMode::Doubles:
        case AroundTheClockMode::Trebles:
            return "Bullseye";
        default:
            return "Bull";
        }
    }
    switch (mode) {
    case AroundTheClockMode::Singles:
        return "S" + std::to_string(target);
    case AroundTheClockMode::Doubles:
        return "D" + std::to_string(target);
    case AroundTheClockMode::Trebles:
        return "T" + std::to_string(target);
    default:
        return std::to_string(target);
    }
}

} // namespace dartomat::core
