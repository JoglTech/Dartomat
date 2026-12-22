#include "core/game/Games.h"

namespace dartomat::core {

GameType EliminationGame::getType() const
{
    return GameType::Elimination;
}

void EliminationGame::onLegStart()
{
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(0);
    }
}

ThrowOutcome EliminationGame::applyDart(const Dart &dart)
{
    const int index = currentPlayer();
    const GameConfig &config = getConfig();
    const int points = dart.getPoints();
    const int score = player(index).getScore() + points;
    const int remaining = config.targetScore - score;

    bool validFinish = true;
    if (config.checkoutRule == CheckoutRule::DoubleOut) {
        validFinish = dart.isDouble();
    } else if (config.checkoutRule == CheckoutRule::MasterOut) {
        validFinish = dart.isDouble() || dart.getRing() == Ring::Treble;
    }

    if (remaining == 0 && validFinish) {
        player(index).setScore(score);
        finishLeg(index);
        return ThrowOutcome::Checkout;
    }
    const bool bust = remaining < 0 || remaining == 0
        || (remaining == 1 && config.checkoutRule != CheckoutRule::StraightOut);
    if (bust) {
        // Players sent back earlier in the turn stay sent back.
        player(index).setScore(getTurnStartScore());
        bustTurn();
        return ThrowOutcome::Bust;
    }

    player(index).setScore(score);
    if (points > 0) {
        std::string sentBack;
        for (int other = 0; other < playerCount(); ++other) {
            if (other != index && player(other).getScore() == score) {
                player(other).setScore(0);
                sentBack += (sentBack.empty() ? "" : ", ") + player(other).getName();
            }
        }
        if (!sentBack.empty()) {
            setTurnNote(sentBack + " back to 0");
        }
    }
    return ThrowOutcome::Scored;
}

std::string EliminationGame::getPlayerDetail(int playerIndex) const
{
    return std::to_string(getConfig().targetScore - getPlayers()[playerIndex].getScore()) + " to go";
}

} // namespace dartomat::core
