#include "core/game/Games.h"

#include <algorithm>

namespace dartomat::core {

GameType Bobs27Game::getType() const
{
    return GameType::Bobs27;
}

int Bobs27Game::getRoundLimit() const
{
    return kRounds;
}

int Bobs27Game::targetPoints(int round)
{
    return round >= kRounds ? 50 : 2 * round;
}

bool Bobs27Game::isOnTarget(int round, const Dart &dart)
{
    if (round >= kRounds) {
        return dart.getRing() == Ring::InnerBull;
    }
    return dart.getRing() == Ring::Double && dart.getSector() == round;
}

std::string Bobs27Game::getTargetText() const
{
    const int round = std::min(getRound(), kRounds);
    return round >= kRounds ? "Bull" : "D" + std::to_string(round);
}

std::string Bobs27Game::getPlayerDetail(int playerIndex) const
{
    return isPlayerOut(playerIndex) ? "Out" : std::string();
}

bool Bobs27Game::isPlayerOut(int playerIndex) const
{
    return playerIndex >= 0 && playerIndex < static_cast<int>(mRules.out.size()) && mRules.out[playerIndex];
}

void Bobs27Game::onLegStart()
{
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(kStartScore);
    }
    mRules.out.assign(playerCount(), false);
}

void Bobs27Game::onTurnStart()
{
    mRules.hit = false;
}

ThrowOutcome Bobs27Game::applyDart(const Dart &dart)
{
    const int round = std::min(getRound(), kRounds);
    if (isOnTarget(round, dart)) {
        Player &thrower = player(currentPlayer());
        thrower.setScore(thrower.getScore() + targetPoints(round));
        mRules.hit = true;
    }
    return ThrowOutcome::Scored;
}

void Bobs27Game::onTurnComplete()
{
    const int index = currentPlayer();
    if (!mRules.hit) {
        Player &thrower = player(index);
        thrower.setScore(thrower.getScore() - targetPoints(std::min(getRound(), kRounds)));
        if (thrower.getScore() <= 0) {
            mRules.out[index] = true;
            setTurnNote("OUT");
        }
    }
    finishIfOver();
}

void Bobs27Game::finishIfOver()
{
    const bool everybodyOut = std::all_of(mRules.out.begin(), mRules.out.end(), [](bool out) { return out; });
    if (!everybodyOut && !isFinalTurn()) {
        return;
    }
    // The highest score wins, also of those who are out (alone: the leg just
    // ends); a tie is a draw.
    int best = -1;
    bool tied = false;
    for (int i = 0; i < playerCount(); ++i) {
        const int score = getPlayers()[i].getScore();
        if (best < 0 || score > getPlayers()[best].getScore()) {
            best = i;
            tied = false;
        } else if (score == getPlayers()[best].getScore()) {
            tied = true;
        }
    }
    finishLeg(tied ? -1 : best);
}

} // namespace dartomat::core
