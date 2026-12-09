#include "core/game/GameEngine.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace dartomat::core {

GameEngine::GameEngine()
    : mState(GameState::NotStarted)
    , mCurrentPlayerIndex(0)
    , mDartsInCurrentTurn(0)
    , mTurnStartScore(0)
    , mTurnComplete(false)
    , mTurnBust(false)
    , mCurrentSetNumber(0)
    , mCurrentLegNumberInSet(0)
    , mLegStarterIndex(0)
{
}

void GameEngine::startGame(const std::vector<std::string> &playerNames, const GameConfig &config)
{
    if (playerNames.empty()) {
        return;
    }

    mConfig = config;

    mPlayers.clear();
    mPlayers.reserve(playerNames.size());
    for (std::size_t i = 0; i < playerNames.size(); ++i) {
        mPlayers.emplace_back(static_cast<int>(i), playerNames[i]);
    }

    mLegsWonInSet.assign(mPlayers.size(), 0);
    mSetsWon.assign(mPlayers.size(), 0);

    mCurrentSetNumber = 1;
    mCurrentLegNumberInSet = 1;
    mLegStarterIndex = 0;
    mCurrentPlayerIndex = 0;
    mDartsInCurrentTurn = 0;
    mUndoStack.clear();

    for (auto &player : mPlayers) {
        player.setScore(mConfig.startingScore);
        player.resetForNewLeg();
    }
    mTurnStartScore = mConfig.startingScore;
    mTurnComplete = false;
    mTurnBust = false;

    mState = GameState::InProgress;
}

ThrowOutcome GameEngine::recordThrow(const Dart &dart)
{
    if (mState != GameState::InProgress || mTurnComplete) {
        return ThrowOutcome::Ignored;
    }

    const int playerIndex = mCurrentPlayerIndex;
    Player &player = mPlayers[playerIndex];
    const int scoreBefore = player.getScore();

    Snapshot snapshot;
    snapshot.playerIndex = playerIndex;
    snapshot.playerScoreBefore = scoreBefore;
    snapshot.turnStartScoreBefore = mTurnStartScore;
    snapshot.turnCompleteBefore = mTurnComplete;
    snapshot.turnBustBefore = mTurnBust;
    snapshot.currentPlayerIndexBefore = mCurrentPlayerIndex;
    snapshot.dartsInCurrentTurnBefore = mDartsInCurrentTurn;
    snapshot.stateBefore = mState;
    snapshot.currentSetNumberBefore = mCurrentSetNumber;
    snapshot.currentLegNumberInSetBefore = mCurrentLegNumberInSet;
    snapshot.legsWonInSetBefore = mLegsWonInSet;
    snapshot.setsWonBefore = mSetsWon;
    snapshot.legStarterIndexBefore = mLegStarterIndex;
    mUndoStack.push_back(std::move(snapshot));

    player.recordThrow(dart);
    ++mDartsInCurrentTurn;

    const int remaining = scoreBefore - dart.getPoints();

    bool bust = false;
    bool checkedOut = false;

    if (remaining < 0) {
        bust = true;
    } else if (remaining == 0) {
        if (isCheckoutValid(dart)) {
            checkedOut = true;
        } else {
            bust = true;
        }
    } else if (remaining == 1 && mConfig.checkoutRule == CheckoutRule::DoubleOut) {
        // No possible double finishes on a remaining score of 1.
        bust = true;
    }

    if (checkedOut) {
        player.setScore(0);
        ++mLegsWonInSet[playerIndex];

        if (mLegsWonInSet[playerIndex] >= mConfig.legsToWinSet) {
            ++mSetsWon[playerIndex];
            mState = (mSetsWon[playerIndex] >= mConfig.setsToWinMatch)
                ? GameState::MatchFinished
                : GameState::SetFinished;
        } else {
            mState = GameState::LegFinished;
        }
        return ThrowOutcome::Checkout;
    }

    if (bust) {
        // The whole turn is void, not just this dart: earlier darts of the
        // same turn don't count either.
        player.setScore(mTurnStartScore);
        mTurnComplete = true;
        mTurnBust = true;
        return ThrowOutcome::Bust;
    }

    player.setScore(remaining);

    if (mDartsInCurrentTurn >= 3) {
        mTurnComplete = true;
    }
    return ThrowOutcome::Scored;
}

void GameEngine::undoLastThrow()
{
    if (mUndoStack.empty()) {
        return;
    }

    Snapshot snapshot = std::move(mUndoStack.back());
    mUndoStack.pop_back();

    Player &player = mPlayers[snapshot.playerIndex];
    player.undoLastThrow();
    player.setScore(snapshot.playerScoreBefore);
    mTurnStartScore = snapshot.turnStartScoreBefore;
    mTurnComplete = snapshot.turnCompleteBefore;
    mTurnBust = snapshot.turnBustBefore;

    mCurrentPlayerIndex = snapshot.currentPlayerIndexBefore;
    mDartsInCurrentTurn = snapshot.dartsInCurrentTurnBefore;
    mState = snapshot.stateBefore;
    mCurrentSetNumber = snapshot.currentSetNumberBefore;
    mCurrentLegNumberInSet = snapshot.currentLegNumberInSetBefore;
    mLegsWonInSet = snapshot.legsWonInSetBefore;
    mSetsWon = snapshot.setsWonBefore;
    mLegStarterIndex = snapshot.legStarterIndexBefore;
}

void GameEngine::startNextLeg()
{
    if (mState != GameState::LegFinished && mState != GameState::SetFinished) {
        return;
    }

    if (mState == GameState::SetFinished) {
        ++mCurrentSetNumber;
        mCurrentLegNumberInSet = 0;
        std::fill(mLegsWonInSet.begin(), mLegsWonInSet.end(), 0);
    }

    for (auto &player : mPlayers) {
        player.setScore(mConfig.startingScore);
        player.resetForNewLeg();
    }

    ++mCurrentLegNumberInSet;
    mLegStarterIndex = (mLegStarterIndex + 1) % static_cast<int>(mPlayers.size());
    mCurrentPlayerIndex = mLegStarterIndex;
    mDartsInCurrentTurn = 0;
    mTurnStartScore = mConfig.startingScore;
    mTurnComplete = false;
    mTurnBust = false;

    // The undo stack cannot cross a leg reset (player histories/scores are
    // reset outside of recordThrow's per-throw snapshots), so start clean.
    mUndoStack.clear();

    mState = GameState::InProgress;
}

bool GameEngine::endTurn()
{
    if (mState != GameState::InProgress) {
        return false;
    }
    // Not undoable on its own: undoing the previous player's last dart
    // restores their (then still open) turn via that dart's snapshot.
    advanceTurn();
    return true;
}

bool GameEngine::isTurnComplete() const
{
    return mTurnComplete;
}

bool GameEngine::isTurnBust() const
{
    return mTurnBust;
}

bool GameEngine::canUndo() const
{
    return !mUndoStack.empty();
}

bool GameEngine::canFinishWithOneDart(int score, CheckoutRule rule)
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

bool GameEngine::isCheckoutValid(const Dart &finishingDart) const
{
    switch (mConfig.checkoutRule) {
    case CheckoutRule::StraightOut:
        return true;
    case CheckoutRule::DoubleOut:
        return finishingDart.isDouble();
    case CheckoutRule::MasterOut:
        return finishingDart.isDouble() || finishingDart.getRing() == Ring::Treble;
    }
    return false;
}

void GameEngine::advanceTurn()
{
    mDartsInCurrentTurn = 0;
    mCurrentPlayerIndex = (mCurrentPlayerIndex + 1) % static_cast<int>(mPlayers.size());
    mTurnStartScore = mPlayers[mCurrentPlayerIndex].getScore();
    mTurnComplete = false;
    mTurnBust = false;
}

GameState GameEngine::getState() const
{
    return mState;
}

const GameConfig &GameEngine::getConfig() const
{
    return mConfig;
}

const std::vector<Player> &GameEngine::getPlayers() const
{
    return mPlayers;
}

int GameEngine::getCurrentPlayerIndex() const
{
    return mCurrentPlayerIndex;
}

int GameEngine::getDartsThrownInCurrentTurn() const
{
    return mDartsInCurrentTurn;
}

int GameEngine::getCurrentSetNumber() const
{
    return mCurrentSetNumber;
}

int GameEngine::getCurrentLegNumberInSet() const
{
    return mCurrentLegNumberInSet;
}

int GameEngine::getLegsWon(int playerIndex) const
{
    return mLegsWonInSet[playerIndex];
}

int GameEngine::getSetsWon(int playerIndex) const
{
    return mSetsWon[playerIndex];
}

} // namespace dartomat::core