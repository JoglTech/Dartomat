#include "core/game/Games.h"

#include <algorithm>

namespace dartomat::core {

GameType Checkout121Game::getType() const
{
    return GameType::Checkout121;
}

int Checkout121Game::getRoundLimit() const
{
    const int rounds = getConfig().rounds;
    return rounds > 0 ? std::clamp(rounds, kVisitsPerTry, 99) : 30;
}

int Checkout121Game::getTarget(int playerIndex) const
{
    return mRules.target.at(static_cast<std::size_t>(playerIndex));
}

int Checkout121Game::getCheckouts(int playerIndex) const
{
    return mRules.checkouts.at(static_cast<std::size_t>(playerIndex));
}

int Checkout121Game::getBestTarget(int playerIndex) const
{
    return mRules.bestTarget.at(static_cast<std::size_t>(playerIndex));
}

std::string Checkout121Game::getTargetText() const
{
    const auto index = static_cast<std::size_t>(getCurrentPlayerIndex());
    if (index >= mRules.target.size()) {
        return {};
    }
    // The turn being thrown: visit counts it already.
    const int visit = std::clamp(mRules.visit[index], 1, kVisitsPerTry);
    return std::to_string(mRules.target[index]) + " · " + std::to_string(visit) + "/"
        + std::to_string(kVisitsPerTry);
}

std::string Checkout121Game::getPlayerDetail(int playerIndex) const
{
    const auto index = static_cast<std::size_t>(playerIndex);
    if (index >= mRules.target.size()) {
        return {};
    }
    const int checkouts = mRules.checkouts[index];
    return "Target " + std::to_string(mRules.target[index]) + " · " + std::to_string(checkouts)
        + (checkouts == 1 ? " checkout" : " checkouts");
}

void Checkout121Game::onLegStart()
{
    const auto count = static_cast<std::size_t>(playerCount());
    mRules.target.assign(count, kStartTarget);
    mRules.visit.assign(count, 0);
    mRules.checkouts.assign(count, 0);
    mRules.bestTarget.assign(count, 0);
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(kStartTarget);
    }
}

void Checkout121Game::onTurnStart()
{
    ++mRules.visit[static_cast<std::size_t>(currentPlayer())];
}

ThrowOutcome Checkout121Game::applyDart(const Dart &dart)
{
    const int index = currentPlayer();
    const auto i = static_cast<std::size_t>(index);
    Player &thrower = player(index);
    const int left = thrower.getScore() - dart.getPoints();
    if (left < 0 || left == 1 || (left == 0 && !dart.isDouble())) {
        thrower.setScore(getTurnStartScore());
        bustTurn();
        return ThrowOutcome::Bust;
    }
    thrower.setScore(left);
    if (left == 0) {
        // Checked out: the next try aims one higher, starting with the next turn.
        ++mRules.checkouts[i];
        mRules.bestTarget[i] = std::max(mRules.bestTarget[i], mRules.target[i]);
        ++mRules.target[i];
        mRules.visit[i] = 0;
        thrower.setScore(mRules.target[i]);
        setTurnNote("CHECKOUT");
        completeTurn();
    }
    return ThrowOutcome::Scored;
}

void Checkout121Game::onTurnComplete()
{
    const int index = currentPlayer();
    const auto i = static_cast<std::size_t>(index);
    if (mRules.visit[i] >= kVisitsPerTry) {
        // Not checked out within the 9 darts.
        mRules.target[i] = std::max(kStartTarget, mRules.target[i] - 1);
        mRules.visit[i] = 0;
        player(index).setScore(mRules.target[i]);
        setTurnNote("MISSED");
    }
    if (isFinalTurn()) {
        finishLeg(findWinner());
    }
}

int Checkout121Game::findWinner() const
{
    int best = -1;
    bool tied = false;
    const auto better = [this](std::size_t a, std::size_t b) {
        if (mRules.checkouts[a] != mRules.checkouts[b]) {
            return mRules.checkouts[a] > mRules.checkouts[b] ? 1 : -1;
        }
        if (mRules.bestTarget[a] != mRules.bestTarget[b]) {
            return mRules.bestTarget[a] > mRules.bestTarget[b] ? 1 : -1;
        }
        return 0;
    };
    for (int i = 0; i < playerCount(); ++i) {
        if (best < 0) {
            best = i;
            continue;
        }
        const int comparison = better(static_cast<std::size_t>(i), static_cast<std::size_t>(best));
        if (comparison > 0) {
            best = i;
            tied = false;
        } else if (comparison == 0) {
            tied = true;
        }
    }
    return tied ? -1 : best;
}

} // namespace dartomat::core
