#include "app/controllers/GameController.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QSet>
#include <QString>
#include <QStringList>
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

// Reads options[key] into `value` if present; false if it isn't a number
// in [min, max].
bool readInt(const QVariantMap &options, const char *key, int min, int max, int &value)
{
    const QString name = QString::fromLatin1(key);
    if (!options.contains(name)) {
        return true;
    }
    bool ok = false;
    const int read = options.value(name).toInt(&ok);
    if (!ok || read < min || read > max) {
        return false;
    }
    value = read;
    return true;
}

template <typename Enum>
bool readEnum(const QVariantMap &options, const char *key, Enum last, Enum &value)
{
    int number = static_cast<int>(value);
    if (!readInt(options, key, 0, static_cast<int>(last), number)) {
        return false;
    }
    value = static_cast<Enum>(number);
    return true;
}

} // namespace

GameController *GameController::sInstance = nullptr;

GameController::GameController(storage::Database *database, QObject *parent)
    : QObject(parent)
    , mDatabase(database)
    , mGame(core::createGame(core::GameType::X01))
    , mMatchConfirmed(false)
    , mBoardConnected(false)
    , mFillingTurn(false)
    , mBullOffActive(false)
    , mBullOffGameType(0)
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

QVariantMap GameController::configToMap(const core::GameConfig &config)
{
    return QVariantMap {
        { QStringLiteral("gameType"), static_cast<int>(config.type) },
        { QStringLiteral("legsToWinSet"), config.legsToWinSet },
        { QStringLiteral("setsToWinMatch"), config.setsToWinMatch },
        { QStringLiteral("startingScore"), config.startingScore },
        { QStringLiteral("checkInRule"), static_cast<int>(config.checkInRule) },
        { QStringLiteral("checkoutRule"), static_cast<int>(config.checkoutRule) },
        { QStringLiteral("cricketMode"), static_cast<int>(config.cricketMode) },
        { QStringLiteral("aroundTheClockMode"), static_cast<int>(config.aroundTheClockMode) },
        { QStringLiteral("aroundTheClockBull"), config.aroundTheClockBull },
        { QStringLiteral("rounds"), config.rounds },
        { QStringLiteral("targetScore"), config.targetScore },
        { QStringLiteral("lives"), config.lives },
    };
}

bool GameController::configFromMap(int gameType, const QVariantMap &options, core::GameConfig &config)
{
    if (!core::isValidGameType(gameType)) {
        return false;
    }
    core::GameConfig read;
    read.type = static_cast<core::GameType>(gameType);
    read.legsToWinSet = 1;
    read.setsToWinMatch = 1;
    if (read.type == core::GameType::Elimination) {
        read.checkoutRule = core::CheckoutRule::StraightOut;
    }

    const bool ok = readInt(options, "legsToWinSet", 1, 21, read.legsToWinSet)
        && readInt(options, "setsToWinMatch", 1, 13, read.setsToWinMatch)
        && readInt(options, "startingScore", 2, 9999, read.startingScore)
        && readEnum(options, "checkInRule", core::CheckInRule::MasterIn, read.checkInRule)
        && readEnum(options, "checkoutRule", core::CheckoutRule::MasterOut, read.checkoutRule)
        && readEnum(options, "cricketMode", core::CricketMode::NoScore, read.cricketMode)
        && readEnum(options, "aroundTheClockMode", core::AroundTheClockMode::Trebles, read.aroundTheClockMode)
        && readInt(options, "rounds", 0, 99, read.rounds)
        && readInt(options, "targetScore", 2, 9999, read.targetScore)
        && readInt(options, "lives", 1, 9, read.lives);
    if (!ok) {
        return false;
    }
    if (options.contains(QStringLiteral("aroundTheClockBull"))) {
        read.aroundTheClockBull = options.value(QStringLiteral("aroundTheClockBull")).toBool();
    }
    config = read;
    return true;
}

GameController::GameState GameController::getState() const
{
    return static_cast<GameState>(mGame->getState());
}

GameController::GameType GameController::getGameType() const
{
    return static_cast<GameType>(mGame->getType());
}

QString GameController::getGameName() const
{
    if (mGame->getType() == core::GameType::X01) {
        return QString::number(mGame->getConfig().startingScore);
    }
    return QString::fromStdString(core::gameName(mGame->getType()));
}

QVariantMap GameController::getGameOptions() const
{
    return configToMap(mGame->getConfig());
}

bool GameController::isAwaitingConfirmation() const
{
    return mGame->getState() == core::GameState::MatchFinished && !mMatchConfirmed;
}

QVariantList GameController::getPlayers() const
{
    QVariantList players;
    const auto &gamePlayers = mGame->getPlayers();
    const bool inProgress = mGame->getState() == core::GameState::InProgress;

    const auto *x01 = dynamic_cast<const core::X01Game *>(mGame.get());

    for (std::size_t i = 0; i < gamePlayers.size(); ++i) {
        const int index = static_cast<int>(i);
        players.append(QVariantMap {
            // 3-dart averages, X01 only (-1 otherwise; 0 darts: nothing to show yet).
            { QStringLiteral("legAverage"), x01 ? x01->getLegAverage(index) : -1.0 },
            { QStringLiteral("matchAverage"), x01 ? x01->getMatchAverage(index) : -1.0 },
            { QStringLiteral("legDarts"), x01 ? x01->getLegDarts(index) : 0 },
            { QStringLiteral("matchDarts"), x01 ? x01->getMatchDarts(index) : 0 },
            { QStringLiteral("storageId"), i < mStoragePlayerIds.size() ? mStoragePlayerIds[i] : -1 },
            { QStringLiteral("name"), QString::fromStdString(gamePlayers[i].getName()) },
            { QStringLiteral("score"), gamePlayers[i].getScore() },
            { QStringLiteral("scoreText"), QString::fromStdString(mGame->getScoreText(index)) },
            { QStringLiteral("detail"), QString::fromStdString(mGame->getPlayerDetail(index)) },
            { QStringLiteral("out"), mGame->isPlayerOut(index) },
            { QStringLiteral("legsWon"), mGame->getLegsWon(index) },
            { QStringLiteral("setsWon"), mGame->getSetsWon(index) },
            { QStringLiteral("isCurrent"), inProgress && index == mGame->getCurrentPlayerIndex() },
        });
    }
    return players;
}

int GameController::getCurrentPlayerIndex() const
{
    return mGame->getCurrentPlayerIndex();
}

int GameController::getDartsThrownInTurn() const
{
    return mGame->getDartsThrownInCurrentTurn();
}

bool GameController::isTurnComplete() const
{
    return mGame->getState() == core::GameState::InProgress && mGame->isTurnComplete();
}

bool GameController::isTurnBust() const
{
    return isTurnComplete() && mGame->isTurnBust();
}

QVariantList GameController::getCurrentTurnDarts() const
{
    QVariantList darts;
    if (mGame->getPlayers().empty()) {
        return darts;
    }
    const std::vector<core::Dart> &turn = mGame->getCurrentTurnDarts();
    for (std::size_t i = 0; i < turn.size(); ++i) {
        const core::Dart &dart = turn[i];
        // The turn's darts are the last ones recorded.
        const std::size_t fromEnd = turn.size() - i;
        const bool uncertain = mMatchThrows.size() >= fromEnd && mMatchThrows[mMatchThrows.size() - fromEnd].uncertain;
        darts.append(QVariantMap {
            { QStringLiteral("sector"), dart.getSector() },
            { QStringLiteral("ring"), static_cast<int>(dart.getRing()) },
            { QStringLiteral("points"), dart.getPoints() },
            { QStringLiteral("uncertain"), uncertain },
        });
    }
    return darts;
}

int GameController::getLastLegWinnerIndex() const
{
    return mGame->getLastLegWinnerIndex();
}

bool GameController::isLastLegDrawn() const
{
    return mGame->isLastLegDrawn();
}

int GameController::getRound() const
{
    return mGame->getRound();
}

int GameController::getRoundLimit() const
{
    return mGame->getRoundLimit();
}

QString GameController::getTargetText() const
{
    if (mGame->getState() != core::GameState::InProgress) {
        return {};
    }
    return QString::fromStdString(mGame->getTargetText());
}

QString GameController::getTurnNote() const
{
    return QString::fromStdString(mGame->getTurnNote());
}

QVariantList GameController::getCricketMarks() const
{
    QVariantList rows;
    const auto *cricket = dynamic_cast<const core::CricketGame *>(mGame.get());
    if (!cricket) {
        return rows;
    }
    for (std::size_t i = 0; i < mGame->getPlayers().size(); ++i) {
        const int index = static_cast<int>(i);
        QVariantList marks;
        for (int target = 0; target < core::CricketRules::kTargets; ++target) {
            marks.append(cricket->getMarks(index, target));
        }
        rows.append(QVariantMap {
            { QStringLiteral("marks"), marks },
            { QStringLiteral("points"), mGame->getPlayers()[i].getScore() },
        });
    }
    return rows;
}

QVariantList GameController::getCricketDeadTargets() const
{
    QVariantList dead;
    const auto *cricket = dynamic_cast<const core::CricketGame *>(mGame.get());
    if (!cricket) {
        return dead;
    }
    for (int target = 0; target < core::CricketRules::kTargets; ++target) {
        dead.append(cricket->isTargetDead(target));
    }
    return dead;
}

int GameController::getCurrentSet() const
{
    return mGame->getCurrentSetNumber();
}

int GameController::getCurrentLeg() const
{
    return mGame->getCurrentLegNumberInSet();
}

int GameController::getStartingScore() const
{
    return mGame->getConfig().startingScore;
}

GameController::CheckoutRule GameController::getCheckoutRule() const
{
    return static_cast<CheckoutRule>(mGame->getConfig().checkoutRule);
}

GameController::CheckInRule GameController::getCheckInRule() const
{
    return static_cast<CheckInRule>(mGame->getConfig().checkInRule);
}

int GameController::getLegsToWinSet() const
{
    return mGame->getConfig().legsToWinSet;
}

int GameController::getSetsToWinMatch() const
{
    return mGame->getConfig().setsToWinMatch;
}

bool GameController::canUndo() const
{
    if (mBullOffActive) {
        return mBullOff.canUndo();
    }
    return !mMatchConfirmed && mGame->canUndo();
}

bool GameController::isBullOffActive() const
{
    return mBullOffActive;
}

int GameController::getTurnScore() const
{
    if (mGame->getType() != core::GameType::X01 || mGame->isTurnBust()) {
        return 0;
    }
    const int index = mGame->getCurrentPlayerIndex();
    return mGame->getTurnStartScore() - mGame->getPlayers()[static_cast<std::size_t>(index)].getScore();
}

QVariantList GameController::getBullOffPlayers() const
{
    QVariantList players;
    if (!mBullOffActive) {
        return players;
    }
    const auto &gamePlayers = mGame->getPlayers();
    for (std::size_t i = 0; i < gamePlayers.size(); ++i) {
        const int index = static_cast<int>(i);
        const auto &thrown = mBullOff.getThrow(index);
        players.append(QVariantMap {
            { QStringLiteral("name"), QString::fromStdString(gamePlayers[i].getName()) },
            { QStringLiteral("throwing"), mBullOff.getThrower() == index },
            { QStringLiteral("competing"), mBullOff.isCompeting(index) },
            { QStringLiteral("thrown"), thrown.has_value() },
            { QStringLiteral("sector"), thrown ? thrown->dart.getSector() : 0 },
            { QStringLiteral("ring"), thrown ? static_cast<int>(thrown->dart.getRing()) : 0 },
            { QStringLiteral("distance"), thrown ? thrown->distanceMm : -1.0 },
        });
    }
    return players;
}

int GameController::getBullOffRound() const
{
    return mBullOff.getRound();
}

bool GameController::startBullOff(const QVariantList &playerIds, int gameType, const QVariantMap &options)
{
    // Sets the match up in line-up order (and validates it); play only
    // starts once the bull-off is decided.
    if (!startMatch(playerIds, gameType, options)) {
        return false;
    }
    mBullOffLineUp = playerIds;
    mBullOffGameType = gameType;
    mBullOffOptions = options;
    mBullOff.start(static_cast<int>(mStoragePlayerIds.size()));
    mBullOffActive = !mBullOff.isDecided();
    emit gameChanged();
    return true;
}

void GameController::decideBullOff(int playerIndex)
{
    if (!mBullOffActive) {
        return;
    }
    mBullOff.decide(playerIndex);
    if (mBullOff.isDecided()) {
        finishBullOff();
    }
}

void GameController::finishBullOff()
{
    const std::vector<int> order = mBullOff.getOrder();
    QVariantList ordered;
    for (const int index : order) {
        ordered.append(mBullOffLineUp.value(index));
    }
    const QString winner = QString::fromStdString(mGame->getPlayers()[order.front()].getName());
    mBullOffActive = false;
    beginMatch(ordered, mBullOffGameType, mBullOffOptions, false);
    emit bullOffDecided(winner);
}

bool GameController::startMatch(const QVariantList &playerIds, int gameType, const QVariantMap &options)
{
    mBullOffActive = false;
    mBullOffLineUp.clear();
    return beginMatch(playerIds, gameType, options, true);
}

bool GameController::beginMatch(const QVariantList &playerIds, int gameType, const QVariantMap &options, bool announce)
{
    core::GameConfig config;
    if (!mDatabase || playerIds.isEmpty() || !configFromMap(gameType, options, config)) {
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

    std::unique_ptr<core::Game> game = core::createGame(config.type);
    game->startGame(names, config);
    if (game->getState() != core::GameState::InProgress) {
        return false; // too few players for this game
    }

    mGame = std::move(game);
    mStoragePlayerIds = std::move(storageIds);
    mMatchThrows.clear();
    mMatchConfirmed = false;

    if (announce) {
        emit gameStarted(playerIds);
    }
    emit gameChanged();
    return true;
}

bool GameController::startGame(const QVariantList &playerIds, int startingScore, int checkoutRule,
                               int legsToWinSet, int setsToWinMatch)
{
    return startMatch(playerIds, static_cast<int>(core::GameType::X01),
                      QVariantMap {
                          { QStringLiteral("startingScore"), startingScore },
                          { QStringLiteral("checkoutRule"), checkoutRule },
                          { QStringLiteral("legsToWinSet"), legsToWinSet },
                          { QStringLiteral("setsToWinMatch"), setsToWinMatch },
                      });
}

bool GameController::rematch()
{
    if (!mBullOffLineUp.isEmpty()) {
        // Bull off again, from the original line-up.
        const QVariantList lineUp = mBullOffLineUp;
        const QVariantMap options = mBullOffOptions;
        return startBullOff(lineUp, mBullOffGameType, options);
    }
    if (mStoragePlayerIds.empty()) {
        return false;
    }
    QVariantList ids;
    for (const int id : mStoragePlayerIds) {
        ids.append(id);
    }
    return startMatch(ids, static_cast<int>(mGame->getType()), getGameOptions());
}

void GameController::recordHit(int sector, int ring, double distanceMm)
{
    handleHit(sector, ring, distanceMm, false);
}

void GameController::recordBoardHit(int sector, int ring, double distanceMm)
{
    handleHit(sector, ring, distanceMm, true);
}

void GameController::setBoardConnected(bool connected)
{
    mBoardConnected = connected;
}

void GameController::handleHit(int sector, int ring, double distanceMm, bool fromBoard)
{
    if (mGame->getState() != core::GameState::InProgress) {
        return;
    }

    const core::Score score = isValidRingValue(ring)
        ? mScoringEngine.validate(sector, static_cast<core::Ring>(ring))
        : core::Score();
    if (!score.isValid()) {
        emit invalidHit(sector, ring);
        return;
    }
    if (mBullOffActive) {
        const int round = mBullOff.getRound();
        mBullOff.record(score.getDart(), distanceMm);
        if (mBullOff.isDecided()) {
            finishBullOff();
            return;
        }
        if (mBullOff.getRound() != round) {
            QStringList tied;
            for (int i = 0; i < static_cast<int>(mGame->getPlayers().size()); ++i) {
                if (mBullOff.isCompeting(i)) {
                    tied.append(QString::fromStdString(mGame->getPlayers()[i].getName()));
                }
            }
            emit bullOffTied(tied);
        }
        emit gameChanged();
        return;
    }
    if (mGame->isTurnComplete()) {
        emit hitIgnoredTurnComplete();
        return;
    }

    // A dart entered by hand while a board is connected is one the board
    // missed or got wrong -- unless it is a miss (bounce-outs).
    storage::DartSource source = storage::DartSource::Manual;
    if (fromBoard) {
        source = mBoardConnected ? storage::DartSource::Board : storage::DartSource::Manual;
    } else if (mBoardConnected && score.getDart().getRing() != core::Ring::Miss) {
        source = storage::DartSource::Corrected;
    }
    recordDart(score.getDart(), source);
}

bool GameController::correctDart(int index, int sector, int ring)
{
    if (mBullOffActive || mMatchConfirmed) {
        return false;
    }
    const std::vector<core::Dart> turn = mGame->getCurrentTurnDarts();
    if (index < 0 || index >= static_cast<int>(turn.size())) {
        return false;
    }
    const core::Score score = isValidRingValue(ring)
        ? mScoringEngine.validate(sector, static_cast<core::Ring>(ring))
        : core::Score();
    if (!score.isValid()) {
        emit invalidHit(sector, ring);
        return false;
    }
    const core::Dart corrected = score.getDart();
    const core::Dart &old = turn[static_cast<std::size_t>(index)];
    if (corrected.getSector() == old.getSector() && corrected.getRing() == old.getRing()) {
        return true; // nothing to change
    }

    // Take the turn back to that dart, then throw it again with the right
    // field and the darts after it as they were.
    const std::size_t takeBack = turn.size() - static_cast<std::size_t>(index);
    if (mMatchThrows.size() < takeBack) {
        return false;
    }
    std::vector<std::pair<core::Dart, storage::RecordedThrow>> after;
    for (std::size_t i = static_cast<std::size_t>(index) + 1; i < turn.size(); ++i) {
        after.emplace_back(turn[i], mMatchThrows[mMatchThrows.size() - (turn.size() - i)]);
    }
    for (std::size_t i = 0; i < takeBack; ++i) {
        if (!mGame->canUndo()) {
            return false; // can't happen within a turn; nothing taken back yet is left as it was
        }
        mGame->undoLastThrow();
        mMatchThrows.pop_back();
    }

    recordDart(corrected, mBoardConnected ? storage::DartSource::Corrected : storage::DartSource::Manual);
    for (const auto &[dart, recorded] : after) {
        // The corrected dart may have ended the turn (bust) or the leg.
        if (mGame->getState() != core::GameState::InProgress || mGame->isTurnComplete()) {
            break;
        }
        recordDart(dart, recorded.source);
        mMatchThrows.back().uncertain = recorded.uncertain;
    }
    emit dartCorrected(index);
    emit gameChanged();
    return true;
}

void GameController::recordDart(const core::Dart &dart, storage::DartSource source)
{
    const int playerIndex = mGame->getCurrentPlayerIndex();
    const auto *x01 = dynamic_cast<const core::X01Game *>(mGame.get());

    storage::RecordedThrow recorded;
    recorded.playerId = mStoragePlayerIds[playerIndex];
    recorded.setNumber = mGame->getCurrentSetNumber();
    recorded.legNumber = mGame->getCurrentLegNumberInSet();
    recorded.sector = dart.getSector();
    recorded.ring = dart.getRing();
    recorded.isCheckoutAttempt = x01 && x01->isCheckoutAttempt();
    recorded.source = source;

    const core::ThrowOutcome outcome = mGame->recordThrow(dart);
    if (outcome == core::ThrowOutcome::Ignored) {
        return;
    }

    recorded.isSuccessfulCheckout = x01 && outcome == core::ThrowOutcome::Checkout;
    mMatchThrows.push_back(recorded);

    emit throwRecorded(playerIndex, dart.getSector(), static_cast<int>(dart.getRing()), dart.getPoints());
    if (!mFillingTurn) {
        emit dartThrown(playerIndex, dart.getSector(), static_cast<int>(dart.getRing()), dart.getPoints());
    }

    if (outcome == core::ThrowOutcome::Bust) {
        emit bust(playerIndex);
    } else if (outcome == core::ThrowOutcome::Checkout) {
        // The winner isn't always the thrower (round games, Killer).
        const int winner = mGame->getLastLegWinnerIndex();
        if (mGame->isLastLegDrawn()) {
            emit legDrawn();
        } else {
            switch (mGame->getState()) {
            case core::GameState::LegFinished:
                emit legWon(winner);
                break;
            case core::GameState::SetFinished:
                emit setWon(winner);
                break;
            case core::GameState::MatchFinished:
                emit matchWon(winner);
                break;
            default:
                break;
            }
        }
    }

    emit gameChanged();
}

void GameController::undoLastThrow()
{
    if (!canUndo()) {
        return;
    }
    if (mBullOffActive) {
        mBullOff.undo();
        emit gameChanged();
        return;
    }

    mGame->undoLastThrow();
    // The game's undo stack only covers the current leg, and every entry
    // in it has a matching entry at the end of the match log.
    mMatchThrows.pop_back();

    emit throwUndone();
    emit gameChanged();
}

void GameController::nextTurn()
{
    if (mBullOffActive || mGame->getState() != core::GameState::InProgress) {
        return;
    }

    // Fill the turn up with misses, so every turn in the log has three
    // darts. In round games the last miss of the last round can end the leg.
    mFillingTurn = true;
    for (int i = 0; i < kDartsPerTurn && !mGame->isTurnComplete()
         && mGame->getState() == core::GameState::InProgress;
         ++i) {
        recordDart(core::Dart(0, core::Ring::Miss), storage::DartSource::Manual);
    }
    mFillingTurn = false;

    const bool passed = mGame->endTurn() && mGame->getState() == core::GameState::InProgress;
    emit gameChanged();
    if (passed) {
        emit turnPassed(mGame->getCurrentPlayerIndex());
    }
}

void GameController::markLastBoardDartUncertain()
{
    // The message follows the dart right away; a dart of this turn only.
    if (mBullOffActive || mMatchThrows.empty() || mGame->getDartsThrownInCurrentTurn() == 0
        || mMatchThrows.back().source != storage::DartSource::Board) {
        return;
    }
    mMatchThrows.back().uncertain = true;
    emit gameChanged();
}

void GameController::handleBoardTakeout()
{
    // During the bull-off the darts are pulled after each round.
    if (mBullOffActive || mGame->getDartsThrownInCurrentTurn() == 0) {
        return;
    }
    nextTurn();
}

void GameController::startNextLeg()
{
    const core::GameState state = mGame->getState();
    if (state != core::GameState::LegFinished && state != core::GameState::SetFinished) {
        return;
    }

    mGame->startNextLeg();
    emit gameChanged();
}

bool GameController::confirmMatchResult()
{
    if (!isAwaitingConfirmation() || !mDatabase) {
        return false;
    }

    storage::GameResult result;
    result.config = mGame->getConfig();
    result.playerIds = mStoragePlayerIds;
    for (std::size_t i = 0; i < mStoragePlayerIds.size(); ++i) {
        result.setsWonByPlayer.push_back(mGame->getSetsWon(static_cast<int>(i)));
    }
    result.winnerPlayerId = mStoragePlayerIds[mGame->getLastLegWinnerIndex()];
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
    mBullOffActive = false;
    mBullOffLineUp.clear();
    mGame = core::createGame(core::GameType::X01);
    mStoragePlayerIds.clear();
    mMatchThrows.clear();
    mMatchConfirmed = false;
    emit gameChanged();
}

} // namespace dartomat::app
