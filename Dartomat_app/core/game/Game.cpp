#include "core/game/Game.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace dartomat::core {

namespace {

constexpr int kDartsPerTurn = 3;

} // namespace

Game::Game() = default;

Game::~Game() = default;

int Game::getMinPlayers() const
{
    return 1;
}

void Game::startGame(const std::vector<std::string> &playerNames, const GameConfig &config)
{
    if (playerNames.empty() || static_cast<int>(playerNames.size()) < getMinPlayers()) {
        return;
    }

    mConfig = config;
    mConfig.type = getType();
    mCommon = Common();
    mCommon.players.reserve(playerNames.size());
    for (std::size_t i = 0; i < playerNames.size(); ++i) {
        mCommon.players.emplace_back(static_cast<int>(i), playerNames[i]);
    }
    mCommon.legsWonInSet.assign(playerNames.size(), 0);
    mCommon.setsWon.assign(playerNames.size(), 0);
    mCommon.setNumber = 1;
    mCommon.legNumberInSet = 1;
    mCommon.legStarter = 0;
    mCommon.state = GameState::InProgress;
    mUndoStack.clear();

    onLegStart();
    beginTurn(0);
}

ThrowOutcome Game::recordThrow(const Dart &dart)
{
    if (mCommon.state != GameState::InProgress || mCommon.turnComplete) {
        return ThrowOutcome::Ignored;
    }

    mUndoStack.push_back(Snapshot { mCommon, saveRules() });

    mCommon.players[mCommon.currentPlayer].recordThrow(dart);
    mCommon.turnDarts.push_back(dart);

    ThrowOutcome outcome = applyDart(dart);
    if (mCommon.state != GameState::InProgress) {
        return ThrowOutcome::Checkout;
    }

    if (static_cast<int>(mCommon.turnDarts.size()) >= kDartsPerTurn) {
        mCommon.turnComplete = true;
    }
    if (mCommon.turnComplete) {
        onTurnComplete();
        if (mCommon.state != GameState::InProgress) {
            outcome = ThrowOutcome::Checkout;
        }
    }
    return outcome;
}

bool Game::endTurn()
{
    if (mCommon.state != GameState::InProgress) {
        return false;
    }
    // Not undoable on its own: undoing the previous player's last dart
    // restores their (then still open) turn via that dart's snapshot.
    if (!mCommon.turnComplete) {
        mCommon.turnComplete = true;
        onTurnComplete();
        if (mCommon.state != GameState::InProgress) {
            return true;
        }
    }

    const int previous = mCommon.currentPlayer;
    const int next = nextActivePlayer(previous);
    const int count = playerCount();
    const auto relative = [&](int index) { return (index - mCommon.legStarter + count) % count; };
    if (relative(next) <= relative(previous)) {
        ++mCommon.round;
    }
    beginTurn(next);
    return true;
}

bool Game::isTurnComplete() const
{
    return mCommon.turnComplete;
}

bool Game::isTurnBust() const
{
    return mCommon.turnBust;
}

void Game::undoLastThrow()
{
    if (mUndoStack.empty()) {
        return;
    }
    Snapshot snapshot = std::move(mUndoStack.back());
    mUndoStack.pop_back();
    mCommon = std::move(snapshot.common);
    restoreRules(snapshot.rules);
}

bool Game::canUndo() const
{
    return !mUndoStack.empty();
}

void Game::startNextLeg()
{
    if (mCommon.state != GameState::LegFinished && mCommon.state != GameState::SetFinished) {
        return;
    }

    if (mCommon.state == GameState::SetFinished) {
        ++mCommon.setNumber;
        mCommon.legNumberInSet = 0;
        std::fill(mCommon.legsWonInSet.begin(), mCommon.legsWonInSet.end(), 0);
    }

    for (auto &player : mCommon.players) {
        player.resetForNewLeg();
    }
    ++mCommon.legNumberInSet;
    mCommon.legStarter = (mCommon.legStarter + 1) % playerCount();
    mCommon.round = 1;
    mCommon.lastLegWinner = -1;
    mCommon.lastLegDrawn = false;
    mCommon.state = GameState::InProgress;

    // The undo stack doesn't cross a leg reset.
    mUndoStack.clear();

    onLegStart();
    beginTurn(mCommon.legStarter);
}

GameState Game::getState() const
{
    return mCommon.state;
}

const GameConfig &Game::getConfig() const
{
    return mConfig;
}

const std::vector<Player> &Game::getPlayers() const
{
    return mCommon.players;
}

int Game::getCurrentPlayerIndex() const
{
    return mCommon.currentPlayer;
}

int Game::getDartsThrownInCurrentTurn() const
{
    return static_cast<int>(mCommon.turnDarts.size());
}

const std::vector<Dart> &Game::getCurrentTurnDarts() const
{
    return mCommon.turnDarts;
}

int Game::getCurrentSetNumber() const
{
    return mCommon.setNumber;
}

int Game::getCurrentLegNumberInSet() const
{
    return mCommon.legNumberInSet;
}

int Game::getRound() const
{
    return mCommon.round;
}

int Game::getLegsWon(int playerIndex) const
{
    return mCommon.legsWonInSet[playerIndex];
}

int Game::getSetsWon(int playerIndex) const
{
    return mCommon.setsWon[playerIndex];
}

int Game::getLastLegWinnerIndex() const
{
    return mCommon.lastLegWinner;
}

bool Game::isLastLegDrawn() const
{
    return mCommon.lastLegDrawn;
}

std::string Game::getScoreText(int playerIndex) const
{
    return std::to_string(mCommon.players[playerIndex].getScore());
}

std::string Game::getPlayerDetail(int) const
{
    return {};
}

bool Game::isPlayerOut(int) const
{
    return false;
}

std::string Game::getTargetText() const
{
    return {};
}

int Game::getRoundLimit() const
{
    return 0;
}

const std::string &Game::getTurnNote() const
{
    return mCommon.turnNote;
}

void Game::onTurnStart()
{
}

void Game::onTurnComplete()
{
}

Player &Game::player(int index)
{
    return mCommon.players[index];
}

int Game::playerCount() const
{
    return static_cast<int>(mCommon.players.size());
}

int Game::currentPlayer() const
{
    return mCommon.currentPlayer;
}

int Game::getTurnStartScore() const
{
    return mCommon.turnStartScore;
}

bool Game::isLastTurnOfRound() const
{
    const int count = playerCount();
    const int next = nextActivePlayer(mCommon.currentPlayer);
    const auto relative = [&](int index) { return (index - mCommon.legStarter + count) % count; };
    return relative(next) <= relative(mCommon.currentPlayer);
}

bool Game::isFinalTurn() const
{
    const int limit = getRoundLimit();
    return limit > 0 && mCommon.round >= limit && isLastTurnOfRound();
}

void Game::bustTurn()
{
    mCommon.turnComplete = true;
    mCommon.turnBust = true;
    mCommon.turnNote = "BUST";
}

void Game::completeTurn()
{
    mCommon.turnComplete = true;
}

void Game::setTurnNote(const std::string &note)
{
    mCommon.turnNote = note;
}

void Game::finishLeg(int winnerIndex)
{
    mCommon.turnComplete = true;
    mCommon.lastLegWinner = winnerIndex;
    mCommon.lastLegDrawn = winnerIndex < 0;
    if (winnerIndex < 0) {
        mCommon.state = GameState::LegFinished;
        return;
    }

    ++mCommon.legsWonInSet[winnerIndex];
    if (mCommon.legsWonInSet[winnerIndex] >= mConfig.legsToWinSet) {
        ++mCommon.setsWon[winnerIndex];
        mCommon.state = mCommon.setsWon[winnerIndex] >= mConfig.setsToWinMatch ? GameState::MatchFinished
                                                                               : GameState::SetFinished;
    } else {
        mCommon.state = GameState::LegFinished;
    }
}

int Game::bestScoreIndex(bool highestWins) const
{
    int best = -1;
    bool tied = false;
    for (int i = 0; i < playerCount(); ++i) {
        if (isPlayerOut(i)) {
            continue;
        }
        const int score = mCommon.players[i].getScore();
        if (best < 0) {
            best = i;
            continue;
        }
        const int bestScore = mCommon.players[best].getScore();
        if (score == bestScore) {
            tied = true;
        } else if (highestWins ? score > bestScore : score < bestScore) {
            best = i;
            tied = false;
        }
    }
    return tied ? -1 : best;
}

int Game::nextActivePlayer(int from) const
{
    const int count = playerCount();
    for (int step = 1; step <= count; ++step) {
        const int candidate = (from + step) % count;
        if (!isPlayerOut(candidate)) {
            return candidate;
        }
    }
    return from;
}

void Game::beginTurn(int playerIndex)
{
    mCommon.currentPlayer = playerIndex;
    mCommon.turnDarts.clear();
    mCommon.turnStartScore = mCommon.players[playerIndex].getScore();
    mCommon.turnComplete = false;
    mCommon.turnBust = false;
    mCommon.turnNote.clear();
    onTurnStart();
}

} // namespace dartomat::core
