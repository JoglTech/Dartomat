#include "core/game/Games.h"

#include <algorithm>
#include <numeric>
#include <random>

namespace dartomat::core {

GameType KillerGame::getType() const
{
    return GameType::Killer;
}

int KillerGame::getMinPlayers() const
{
    return 2;
}

void KillerGame::setSeed(unsigned seed)
{
    mSeed = seed;
}

void KillerGame::onLegStart()
{
    std::vector<int> numbers(20);
    std::iota(numbers.begin(), numbers.end(), 1);
    std::mt19937 generator(mSeed != 0 ? mSeed : std::random_device {}());
    std::shuffle(numbers.begin(), numbers.end(), generator);
    numbers.resize(playerCount());

    mRules.numbers = numbers;
    mRules.lives.assign(playerCount(), std::clamp(getConfig().lives, 1, 9));
    mRules.killer.assign(playerCount(), false);
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(mRules.lives[i]);
    }
}

ThrowOutcome KillerGame::applyDart(const Dart &dart)
{
    if (dart.getRing() != Ring::Double) {
        return ThrowOutcome::Scored;
    }

    const int index = currentPlayer();
    int owner = -1;
    for (int i = 0; i < playerCount(); ++i) {
        if (mRules.numbers[i] == dart.getSector() && !isPlayerOut(i)) {
            owner = i;
        }
    }
    if (owner < 0) {
        return ThrowOutcome::Scored;
    }

    if (owner == index && !mRules.killer[index]) {
        mRules.killer[index] = true;
        setTurnNote("KILLER!");
    } else if (owner == index) {
        --mRules.lives[index];
        setTurnNote(mRules.lives[index] == 0 ? "Killed yourself" : "Own life lost");
    } else if (mRules.killer[index]) {
        --mRules.lives[owner];
        setTurnNote(mRules.lives[owner] == 0 ? getPlayers()[owner].getName() + " is out"
                                             : getPlayers()[owner].getName() + " loses a life");
    } else {
        return ThrowOutcome::Scored; // not a killer yet: hitting others does nothing
    }
    player(owner).setScore(mRules.lives[owner]);

    int alive = 0;
    int survivor = -1;
    for (int i = 0; i < playerCount(); ++i) {
        if (!isPlayerOut(i)) {
            ++alive;
            survivor = i;
        }
    }
    if (alive <= 1) {
        finishLeg(survivor);
        return ThrowOutcome::Checkout;
    }
    if (isPlayerOut(index)) {
        completeTurn(); // out during their own turn
    }
    return ThrowOutcome::Scored;
}

bool KillerGame::isPlayerOut(int playerIndex) const
{
    return playerIndex < static_cast<int>(mRules.lives.size()) && mRules.lives[playerIndex] <= 0;
}

std::string KillerGame::getScoreText(int playerIndex) const
{
    return "\u2665 " + std::to_string(getLives(playerIndex)); // a heart and the lives left
}

std::string KillerGame::getPlayerDetail(int playerIndex) const
{
    if (mRules.numbers.empty()) {
        return {};
    }
    if (isPlayerOut(playerIndex)) {
        return "Out";
    }
    return "Number " + std::to_string(mRules.numbers[playerIndex]) + (mRules.killer[playerIndex] ? " · Killer" : "");
}

std::string KillerGame::getTargetText() const
{
    if (mRules.numbers.empty()) {
        return {};
    }
    const int index = currentPlayer();
    return mRules.killer[index] ? "Opponents' doubles" : "D" + std::to_string(mRules.numbers[index]);
}

int KillerGame::getNumber(int playerIndex) const
{
    return mRules.numbers[playerIndex];
}

int KillerGame::getLives(int playerIndex) const
{
    return mRules.lives[playerIndex];
}

bool KillerGame::isKiller(int playerIndex) const
{
    return mRules.killer[playerIndex];
}

} // namespace dartomat::core
