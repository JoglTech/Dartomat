#include "app/controllers/GameController.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QSet>
#include <QString>
#include <QVariantMap>
#include <algorithm>
#include <string>

namespace dartomat::app {

namespace {

constexpr int kDartsPerTurn = 3;

bool isValidRingValue(int ring)
{
    return ring >= static_cast<int>(core::Ring::Miss) && ring <= static_cast<int>(core::Ring::InnerBull);
}

bool isValidCheckoutRuleValue(int rule)
{
    return rule >= static_cast<int>(core::CheckoutRule::StraightOut) && rule <= static_cast<int>(core::CheckoutRule::MasterOut);
}

} // namespace

GameController *GameController::sInstance = nullptr;

GameController::GameController(storage::Database *database, QObject *parent)
    : QObject(parent)
    , mDatabase(database)
    , mLastLegWinnerIndex(-1)
    , mMatchConfirmed(false)
{
}

GameController::~GameController()
{
    if (sInstance == this) {
        sInstance = nullptr;
    }
}

void GameController::setInstance(GameController *instance)
{
    sInstance = instance;
}

GameController *GameController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT_X(sInstance, "GameController::create", "setInstance() must be called before QML loads");
    QJSEngine::setObjectOwnership(sInstance, QJSEngine::CppOwnership);
    return sInstance;
}

GameController::GameState GameController::getState() const
{
    return static_cast<GameState>(mEngine.getState());
}

bool GameController::isAwaitingConfirmation() const
{
    return mEngine.getState() == core::GameState::MatchFinished && !mMatchConfirmed;
}

QVariantList GameController::getPlayers() const
{
    QVariantList players;
    const auto &enginePlayers = mEngine.getPlayers();
    const bool inProgress = mEngine.getState() == core::GameState::InProgress;

    for (std::size_t i = 0; i < enginePlayers.size(); ++i) {
        const int index = static_cast<int>(i);
        players.append(QVariantMap {
            { QStringLiteral("storageId"), i < mStoragePlayerIds.size() ? mStoragePlayerIds[i] : -1 },
            { QStringLiteral("name"), QString::fromStdString(enginePlayers[i].getName()) },
            { QStringLiteral("score"), enginePlayers[i].getScore() },
            { QStringLiteral("legsWon"), mEngine.getLegsWon(index) },
            { QStringLiteral("setsWon"), mEngine.getSetsWon(index) },
            { QStringLiteral("isCurrent"), inProgress && index == mEngine.getCurrentPlayerIndex() },
        });
    }
    return players;
}

int GameController::getCurrentPlayerIndex() const
{
    return mEngine.getCurrentPlayerIndex();
}

int GameController::getDartsThrownInTurn() const
{
    return mEngine.getDartsThrownInCurrentTurn();
}

bool GameController::isTurnComplete() const
{
    return mEngine.getState() == core::GameState::InProgress && mEngine.isTurnComplete();
}

bool GameController::isTurnBust() const
{
    return isTurnComplete() && mEngine.isTurnBust();
}

QVariantList GameController::getCurrentTurnDarts() const
{
    QVariantList darts;
    const auto &players = mEngine.getPlayers();
    if (players.empty()) {
        return darts;
    }

    const auto &legThrows = players[mEngine.getCurrentPlayerIndex()].getCurrentLegThrows();
    const std::size_t count = std::min<std::size_t>(mEngine.getDartsThrownInCurrentTurn(), legThrows.size());
    for (std::size_t i = legThrows.size() - count; i < legThrows.size(); ++i) {
        const core::Dart &dart = legThrows[i];
        darts.append(QVariantMap {
            { QStringLiteral("sector"), dart.getSector() },
            { QStringLiteral("ring"), static_cast<int>(dart.getRing()) },
            { QStringLiteral("points"), dart.getPoints() },
        });
    }
    return darts;
}

int GameController::getLastLegWinnerIndex() const
{
    return mLastLegWinnerIndex;
}

int GameController::getCurrentSet() const
{
    return mEngine.getCurrentSetNumber();
}

int GameController::getCurrentLeg() const
{
    return mEngine.getCurrentLegNumberInSet();
}

int GameController::getStartingScore() const
{
    return mEngine.getConfig().startingScore;
}

GameController::CheckoutRule GameController::getCheckoutRule() const
{
    return static_cast<CheckoutRule>(mEngine.getConfig().checkoutRule);
}

int GameController::getLegsToWinSet() const
{
    return mEngine.getConfig().legsToWinSet;
}

int GameController::getSetsToWinMatch() const
{
    return mEngine.getConfig().setsToWinMatch;
}

bool GameController::canUndo() const
{
    return !mMatchConfirmed && mEngine.canUndo();
}

bool GameController::startGame(const QVariantList &playerIds, int startingScore, int checkoutRule,
                               int legsToWinSet, int setsToWinMatch)
{
    if (!mDatabase || playerIds.isEmpty() || startingScore < 2 || !isValidCheckoutRuleValue(checkoutRule)
        || legsToWinSet < 1 || setsToWinMatch < 1) {
        return false;
    }

    std::vector<int> storageIds;
    std::vector<std::string> names;
    QSet<int> seen;
    for (const QVariant &value : playerIds) {
        bool ok = false;
        const int id = value.toInt(&ok);
        if (!ok || seen.contains(id)) {
            return false;
        }
        const auto stored = mDatabase->getPlayer(id);
        if (!stored) {
            return false;
        }
        seen.insert(id);
        storageIds.push_back(id);
        names.push_back(stored->name);
    }

    core::GameConfig config;
    config.startingScore = startingScore;
    config.checkoutRule = static_cast<core::CheckoutRule>(checkoutRule);
    config.legsToWinSet = legsToWinSet;
    config.setsToWinMatch = setsToWinMatch;

    mEngine.startGame(names, config);
    mStoragePlayerIds = std::move(storageIds);
    mMatchThrows.clear();
    mLastLegWinnerIndex = -1;
    mMatchConfirmed = false;

    emit gameStarted(playerIds);
    emit gameChanged();
    return true;
}

void GameController::recordHit(int sector, int ring)
{
    if (mEngine.getState() != core::GameState::InProgress) {
        return;
    }

    const core::Score score = isValidRingValue(ring)
        ? mScoringEngine.validate(sector, static_cast<core::Ring>(ring))
        : core::Score();
    if (!score.isValid()) {
        emit invalidHit(sector, ring);
        return;
    }
    if (mEngine.isTurnComplete()) {
        emit hitIgnoredTurnComplete();
        return;
    }

    recordDart(score.getDart());
}

void GameController::recordDart(const core::Dart &dart)
{
    const int playerIndex = mEngine.getCurrentPlayerIndex();
    const int scoreBefore = mEngine.getPlayers()[playerIndex].getScore();

    storage::RecordedThrow recorded;
    recorded.playerId = mStoragePlayerIds[playerIndex];
    recorded.setNumber = mEngine.getCurrentSetNumber();
    recorded.legNumber = mEngine.getCurrentLegNumberInSet();
    recorded.sector = dart.getSector();
    recorded.ring = dart.getRing();
    recorded.isCheckoutAttempt = core::GameEngine::canFinishWithOneDart(scoreBefore, mEngine.getConfig().checkoutRule);

    const core::ThrowOutcome outcome = mEngine.recordThrow(dart);
    if (outcome == core::ThrowOutcome::Ignored) {
        return;
    }

    recorded.isSuccessfulCheckout = outcome == core::ThrowOutcome::Checkout;
    mMatchThrows.push_back(recorded);

    if (outcome == core::ThrowOutcome::Checkout) {
        mLastLegWinnerIndex = playerIndex;
    }

    emit throwRecorded(playerIndex, dart.getSector(), static_cast<int>(dart.getRing()), dart.getPoints());

    if (outcome == core::ThrowOutcome::Bust) {
        emit bust(playerIndex);
    } else if (outcome == core::ThrowOutcome::Checkout) {
        switch (mEngine.getState()) {
        case core::GameState::LegFinished:
            emit legWon(playerIndex);
            break;
        case core::GameState::SetFinished:
            emit setWon(playerIndex);
            break;
        case core::GameState::MatchFinished:
            emit matchWon(playerIndex);
            break;
        default:
            break;
        }
    }

    emit gameChanged();
}

void GameController::undoLastThrow()
{
    if (!canUndo()) {
        return;
    }

    mEngine.undoLastThrow();
    // The engine's undo stack only covers the current leg, and every entry
    // in it has a matching entry at the end of the match log.
    mMatchThrows.pop_back();

    // If the undone throw was the checkout, no leg has been won "just now"
    // any more. (A still-finished state can't happen: the checkout dart is
    // always the last thing recorded before a leg ends.)
    if (mEngine.getState() == core::GameState::InProgress) {
        mLastLegWinnerIndex = -1;
    }

    emit throwUndone();
    emit gameChanged();
}

void GameController::nextTurn()
{
    if (mEngine.getState() != core::GameState::InProgress) {
        return;
    }

    // A miss can never bust or check out, so this always ends with the
    // turn complete after at most three darts.
    for (int i = 0; i < kDartsPerTurn && !mEngine.isTurnComplete(); ++i) {
        recordDart(core::Dart(0, core::Ring::Miss));
    }

    mEngine.endTurn();
    emit gameChanged();
}

void GameController::handleBoardTakeout()
{
    if (mEngine.getDartsThrownInCurrentTurn() == 0) {
        return;
    }
    nextTurn();
}

void GameController::startNextLeg()
{
    const core::GameState state = mEngine.getState();
    if (state != core::GameState::LegFinished && state != core::GameState::SetFinished) {
        return;
    }

    mEngine.startNextLeg();
    mLastLegWinnerIndex = -1;
    emit gameChanged();
}

bool GameController::confirmMatchResult()
{
    if (!isAwaitingConfirmation() || !mDatabase) {
        return false;
    }

    storage::GameResult result;
    result.config = mEngine.getConfig();
    result.playerIds = mStoragePlayerIds;
    for (std::size_t i = 0; i < mStoragePlayerIds.size(); ++i) {
        result.setsWonByPlayer.push_back(mEngine.getSetsWon(static_cast<int>(i)));
    }
    result.winnerPlayerId = mStoragePlayerIds[mLastLegWinnerIndex];
    result.throws = mMatchThrows;

    const int gameId = mDatabase->saveCompletedGame(result);
    if (gameId < 0) {
        emit matchSaveFailed();
        return false;
    }

    mMatchConfirmed = true;
    emit matchSaved(gameId);
    emit gameChanged();
    return true;
}

void GameController::abandonGame()
{
    mEngine = core::GameEngine();
    mStoragePlayerIds.clear();
    mMatchThrows.clear();
    mLastLegWinnerIndex = -1;
    mMatchConfirmed = false;
    emit gameChanged();
}

} // namespace dartomat::app
