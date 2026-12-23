#include "core/game/Games.h"

namespace dartomat::core {

namespace {

bool opensLeg(const Dart &dart, CheckInRule rule)
{
    switch (rule) {
    case CheckInRule::StraightIn:
        return true;
    case CheckInRule::DoubleIn:
        return dart.isDouble();
    case CheckInRule::MasterIn:
        return dart.isDouble() || dart.getRing() == Ring::Treble;
    }
    return false;
}

double threeDartAverage(int points, int darts)
{
    return darts > 0 ? 3.0 * points / darts : 0.0;
}

bool finishesLeg(const Dart &dart, CheckoutRule rule)
{
    switch (rule) {
    case CheckoutRule::StraightOut:
        return true;
    case CheckoutRule::DoubleOut:
        return dart.isDouble();
    case CheckoutRule::MasterOut:
        return dart.isDouble() || dart.getRing() == Ring::Treble;
    }
    return false;
}

} // namespace

GameType X01Game::getType() const
{
    return GameType::X01;
}

void X01Game::onLegStart()
{
    for (int i = 0; i < playerCount(); ++i) {
        player(i).setScore(getConfig().startingScore);
    }
    mRules.checkedIn.assign(playerCount(), getConfig().checkInRule == CheckInRule::StraightIn);
    mRules.legPoints.assign(playerCount(), 0);
    mRules.legDarts.assign(playerCount(), 0);
    if (getCurrentSetNumber() == 1 && getCurrentLegNumberInSet() == 1) { // a new match
        mRules.matchPoints.assign(playerCount(), 0);
        mRules.matchDarts.assign(playerCount(), 0);
    }
}

void X01Game::onTurnStart()
{
    mRules.checkedInAtTurnStart = mRules.checkedIn[currentPlayer()];
}

ThrowOutcome X01Game::applyDart(const Dart &dart)
{
    const int index = currentPlayer();
    const int scoreBefore = getPlayers()[index].getScore();
    const ThrowOutcome outcome = scoreDart(dart);

    // Whatever the dart did to the score -- a bust gives the turn's points back.
    const int points = scoreBefore - getPlayers()[index].getScore();
    mRules.legPoints[index] += points;
    mRules.matchPoints[index] += points;
    ++mRules.legDarts[index];
    ++mRules.matchDarts[index];
    return outcome;
}

ThrowOutcome X01Game::scoreDart(const Dart &dart)
{
    const int index = currentPlayer();
    Player &thrower = player(index);
    const GameConfig &config = getConfig();

    if (!mRules.checkedIn[index]) {
        if (!opensLeg(dart, config.checkInRule)) {
            return ThrowOutcome::Scored; // doesn't count before the opening double
        }
        mRules.checkedIn[index] = true;
    }

    const int remaining = thrower.getScore() - dart.getPoints();
    const bool validFinish = finishesLeg(dart, config.checkoutRule);

    if (remaining == 0 && validFinish) {
        thrower.setScore(0);
        finishLeg(index);
        return ThrowOutcome::Checkout;
    }

    // 1 left can't be finished with a double or treble.
    const bool bust = remaining < 0 || remaining == 0
        || (remaining == 1 && config.checkoutRule != CheckoutRule::StraightOut);
    if (bust) {
        // The whole turn is void, an opening double thrown in it too.
        thrower.setScore(getTurnStartScore());
        mRules.checkedIn[index] = mRules.checkedInAtTurnStart;
        bustTurn();
        return ThrowOutcome::Bust;
    }

    thrower.setScore(remaining);
    return ThrowOutcome::Scored;
}

std::string X01Game::getPlayerDetail(int playerIndex) const
{
    if (!mRules.checkedIn.empty() && !mRules.checkedIn[playerIndex]) {
        return "Not in yet";
    }
    return {};
}

std::string X01Game::getTargetText() const
{
    if (mRules.checkedIn.empty() || mRules.checkedIn[currentPlayer()]) {
        return {};
    }
    return getConfig().checkInRule == CheckInRule::MasterIn ? "Double or treble in" : "Double in";
}

bool X01Game::isCheckedIn(int playerIndex) const
{
    return mRules.checkedIn[playerIndex];
}

double X01Game::getLegAverage(int playerIndex) const
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(mRules.legDarts.size())) {
        return 0.0;
    }
    return threeDartAverage(mRules.legPoints[playerIndex], mRules.legDarts[playerIndex]);
}

int X01Game::getLegDarts(int playerIndex) const
{
    const auto index = static_cast<std::size_t>(playerIndex);
    return playerIndex >= 0 && index < mRules.legDarts.size() ? mRules.legDarts[index] : 0;
}

int X01Game::getMatchDarts(int playerIndex) const
{
    const auto index = static_cast<std::size_t>(playerIndex);
    return playerIndex >= 0 && index < mRules.matchDarts.size() ? mRules.matchDarts[index] : 0;
}

double X01Game::getMatchAverage(int playerIndex) const
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(mRules.matchDarts.size())) {
        return 0.0;
    }
    return threeDartAverage(mRules.matchPoints[playerIndex], mRules.matchDarts[playerIndex]);
}

bool X01Game::isCheckoutAttempt() const
{
    if (getState() != GameState::InProgress || !mRules.checkedIn[currentPlayer()]) {
        return false;
    }
    return canFinishWithOneDart(getPlayers()[currentPlayer()].getScore(), getConfig().checkoutRule);
}

bool X01Game::canFinishWithOneDart(int score, CheckoutRule rule)
{
    if (score == 50) {
        return true; // inner bull counts as a double, so valid under every rule
    }

    const bool isDoubleValue = score >= 2 && score <= 40 && score % 2 == 0;
    const bool isTrebleValue = score >= 3 && score <= 60 && score % 3 == 0;

    switch (rule) {
    case CheckoutRule::StraightOut:
        return (score >= 1 && score <= 20) || score == 25 || isDoubleValue || isTrebleValue;
    case CheckoutRule::DoubleOut:
        return isDoubleValue;
    case CheckoutRule::MasterOut:
        return isDoubleValue || isTrebleValue;
    }
    return false;
}

} // namespace dartomat::core
