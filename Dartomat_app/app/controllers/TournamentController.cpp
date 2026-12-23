#include "app/controllers/TournamentController.h"

#include <QDateTime>
#include <QJSEngine>
#include <QQmlEngine>
#include <QSet>
#include <algorithm>
#include <map>
#include <random>

#include "app/controllers/GameController.h"

namespace dartomat::app {

TournamentController *TournamentController::sInstance = nullptr;

TournamentController::TournamentController(storage::Database *database, GameController *gameController,
                                           QObject *parent)
    : QObject(parent)
    , mDatabase(database)
    , mGameController(gameController)
{
    if (mGameController) {
        connect(mGameController, &GameController::gameStarted, this, &TournamentController::onGameStarted);
        connect(mGameController, &GameController::matchSaved, this, &TournamentController::onMatchSaved);
    }
}

TournamentController::~TournamentController()
{
    if (sInstance == this) {
        sInstance = nullptr;
    }
}

void TournamentController::setInstance(TournamentController *instance)
{
    sInstance = instance;
}

TournamentController *TournamentController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT_X(sInstance, "TournamentController::create", "setInstance() must be called before QML loads");
    QJSEngine::setObjectOwnership(sInstance, QJSEngine::CppOwnership);
    return sInstance;
}

// --- Setup ---------------------------------------------------------------

QString TournamentController::formatName(int format) const
{
    switch (static_cast<core::TournamentFormat>(format)) {
    case core::TournamentFormat::Knockout:
        return tr("Knockout");
    case core::TournamentFormat::League:
        return tr("League");
    case core::TournamentFormat::GroupsKnockout:
        return tr("Groups + knockout");
    }
    return QString();
}

int TournamentController::minPlayers(int format) const
{
    return core::Tournament::getMinPlayers(static_cast<core::TournamentFormat>(format));
}

QString TournamentController::checkSetup(int format, int playerCount, int groupCount, int advancePerGroup) const
{
    if (format < 0 || format > static_cast<int>(core::TournamentFormat::GroupsKnockout)) {
        return tr("Pick a format.");
    }
    core::TournamentSettings settings;
    settings.format = static_cast<core::TournamentFormat>(format);
    settings.groupCount = groupCount;
    settings.advancePerGroup = advancePerGroup;
    switch (core::Tournament::check(playerCount, settings)) {
    case core::Tournament::SetupError::None:
        return QString();
    case core::Tournament::SetupError::TooFewPlayers:
        return tr("%1 needs at least %2 players.").arg(formatName(format)).arg(minPlayers(format));
    case core::Tournament::SetupError::TooManyPlayers:
        return tr("At most %1 players.").arg(core::Tournament::kMaxPlayers);
    case core::Tournament::SetupError::BadGroups:
        return tr("%1 groups need at least %2 players (3 per group).").arg(groupCount).arg(3 * groupCount);
    case core::Tournament::SetupError::BadAdvance:
        return tr("With groups of %1, at most %2 per group can go through.")
            .arg(playerCount / std::max(1, groupCount))
            .arg(playerCount / std::max(1, groupCount) - 1);
    }
    return QString();
}

core::TournamentSettings TournamentController::settingsOf(const storage::StoredTournament &stored)
{
    core::TournamentSettings settings;
    settings.format = static_cast<core::TournamentFormat>(stored.format);
    settings.groupCount = stored.groupCount;
    settings.advancePerGroup = stored.advancePerGroup;
    return settings;
}

bool TournamentController::rebuild(const storage::StoredTournament &stored, core::Tournament &tournament)
{
    if (!tournament.setup(static_cast<int>(stored.playerIds.size()), settingsOf(stored))) {
        return false;
    }
    for (const storage::StoredTournamentResult &result : stored.results) {
        tournament.recordResult(result.matchNumber, result.winnerSeed, result.scoreA, result.scoreB, result.gameId);
    }
    return true;
}

int TournamentController::createTournament(const QString &name, int format, const QVariantList &playerIds,
                                           int gameType, const QVariantMap &gameOptions, int groupCount,
                                           int advancePerGroup, bool shuffle)
{
    if (!mDatabase || !checkSetup(format, static_cast<int>(playerIds.size()), groupCount, advancePerGroup).isEmpty()) {
        return -1;
    }

    storage::StoredTournament stored;
    stored.name = name.trimmed().isEmpty() ? tr("Tournament").toStdString() : name.trimmed().toStdString();
    stored.format = format;
    const bool groups = static_cast<core::TournamentFormat>(format) == core::TournamentFormat::GroupsKnockout;
    stored.groupCount = groups ? groupCount : 0;
    stored.advancePerGroup = groups ? advancePerGroup : 0;
    if (!GameController::configFromMap(gameType, gameOptions, stored.config)) {
        return -1;
    }
    // Every match has two players: the game must allow that.
    if (core::createGame(stored.config.type)->getMinPlayers() > 2) {
        return -1;
    }

    QSet<int> seen;
    for (const QVariant &value : playerIds) {
        bool ok = false;
        const int id = value.toInt(&ok);
        if (!ok || seen.contains(id) || !mDatabase->getPlayer(id)) {
            return -1;
        }
        seen.insert(id);
        stored.playerIds.push_back(id);
    }
    if (shuffle) {
        std::random_device device;
        std::mt19937 generator(device());
        std::shuffle(stored.playerIds.begin(), stored.playerIds.end(), generator);
    }

    const int id = mDatabase->addTournament(stored);
    if (id < 0) {
        return -1;
    }
    emit tournamentsChanged();
    openTournament(id);
    return id;
}

// --- Open tournament -------------------------------------------------------

bool TournamentController::load(int tournamentId)
{
    if (!mDatabase) {
        return false;
    }
    const auto stored = mDatabase->getTournament(tournamentId);
    if (!stored) {
        return false;
    }
    core::Tournament tournament;
    if (!rebuild(*stored, tournament)) {
        return false;
    }
    mStored = *stored;
    mTournament = tournament;
    mLoaded = true;
    return true;
}

bool TournamentController::openTournament(int tournamentId)
{
    const bool loaded = load(tournamentId);
    emit currentChanged();
    return loaded;
}

void TournamentController::closeTournament()
{
    mLoaded = false;
    emit currentChanged();
}

bool TournamentController::removeTournament(int tournamentId)
{
    if (!mDatabase || !mDatabase->removeTournament(tournamentId)) {
        return false;
    }
    if (mLoaded && mStored.id == tournamentId) {
        mLoaded = false;
        emit currentChanged();
    }
    if (mActiveTournamentId == tournamentId) {
        mActiveTournamentId = -1;
        mActiveMatch = -1;
        emit activeMatchChanged();
    }
    emit tournamentsChanged();
    return true;
}

// --- Playing ---------------------------------------------------------------

bool TournamentController::playMatch(int matchNumber, bool bullOff)
{
    if (!mLoaded || !mGameController || matchNumber < 0
        || matchNumber >= static_cast<int>(mTournament.getMatches().size())) {
        return false;
    }
    const core::TournamentMatch &match = mTournament.getMatches()[matchNumber];
    if (!match.isPlayable()) {
        return false;
    }
    const QVariantList ids { mStored.playerIds[match.playerA], mStored.playerIds[match.playerB] };
    const QVariantMap options = GameController::configToMap(mStored.config);
    const int gameType = static_cast<int>(mStored.config.type);

    mStartingMatch = true;
    const bool started = bullOff ? mGameController->startBullOff(ids, gameType, options)
                                 : mGameController->startMatch(ids, gameType, options);
    mStartingMatch = false;
    if (!started) {
        return false;
    }
    mActiveTournamentId = mStored.id;
    mActiveMatch = matchNumber;
    emit activeMatchChanged();
    return true;
}

void TournamentController::onGameStarted()
{
    // Any other game (a rematch, a new game) isn't the tournament match.
    if (mStartingMatch || mActiveTournamentId < 0) {
        return;
    }
    mActiveTournamentId = -1;
    mActiveMatch = -1;
    emit activeMatchChanged();
}

void TournamentController::onMatchSaved(int gameId)
{
    if (mActiveTournamentId < 0 || mActiveMatch < 0 || !mDatabase) {
        return;
    }
    if ((!mLoaded || mStored.id != mActiveTournamentId) && !load(mActiveTournamentId)) {
        return;
    }
    const core::TournamentMatch match = mTournament.getMatches()[mActiveMatch];
    if (!match.isPlayable()) {
        return; // already taken over
    }

    // Who won, and the legs (or sets) of each, from the finished game.
    const int idA = mStored.playerIds[match.playerA];
    const int idB = mStored.playerIds[match.playerB];
    const bool sets = mGameController->getSetsToWinMatch() > 1;
    const QVariantList players = mGameController->getPlayers();
    int scoreA = -1;
    int scoreB = -1;
    for (const QVariant &value : players) {
        const QVariantMap player = value.toMap();
        const int id = player.value(QStringLiteral("storageId")).toInt();
        const int score = player.value(sets ? QStringLiteral("setsWon") : QStringLiteral("legsWon")).toInt();
        if (id == idA) {
            scoreA = score;
        } else if (id == idB) {
            scoreB = score;
        }
    }
    const int winnerIndex = mGameController->getLastLegWinnerIndex();
    if (players.size() != 2 || scoreA < 0 || scoreB < 0 || winnerIndex < 0 || winnerIndex >= players.size()) {
        return; // not this match's game
    }
    const int winnerId = players[winnerIndex].toMap().value(QStringLiteral("storageId")).toInt();
    const int winnerSeed = winnerId == idA ? match.playerA : match.playerB;

    if (!mTournament.recordResult(mActiveMatch, winnerSeed, scoreA, scoreB, gameId)) {
        return;
    }
    storage::StoredTournamentResult result;
    result.matchNumber = mActiveMatch;
    result.winnerSeed = winnerSeed;
    result.scoreA = scoreA;
    result.scoreB = scoreB;
    result.gameId = gameId;
    mDatabase->addTournamentResult(mStored.id, result);
    mStored.results.push_back(result);

    emit matchRecorded(playerName(winnerSeed));
    if (mTournament.isFinished()) {
        mStored.finished = true;
        mStored.winnerPlayerId = mStored.playerIds[mTournament.getWinner()];
        mDatabase->setTournamentWinner(mStored.id, mStored.winnerPlayerId);
        emit tournamentWon(QString::fromStdString(mStored.name), playerName(mTournament.getWinner()));
    }
    emit currentChanged();
    emit tournamentsChanged();
    emit activeMatchChanged();
}

bool TournamentController::isPlayingMatch() const
{
    return mActiveTournamentId >= 0;
}

QString TournamentController::getActiveMatchTitle() const
{
    if (!isPlayingMatch() || !mLoaded || mStored.id != mActiveTournamentId) {
        return QString();
    }
    return QStringLiteral("%1 · %2")
        .arg(QString::fromStdString(mStored.name), stageName(mTournament.getMatches()[mActiveMatch]));
}

// --- Describing for QML ----------------------------------------------------

QString TournamentController::playerName(int seed) const
{
    if (seed < 0 || seed >= static_cast<int>(mStored.playerIds.size())) {
        return QString();
    }
    const auto player = mDatabase ? mDatabase->getPlayer(mStored.playerIds[seed]) : std::nullopt;
    return player ? QString::fromStdString(player->name) : tr("(deleted)");
}

QString TournamentController::roundName(int round) const
{
    const int fromFinal = mTournament.getKnockoutRounds() - round;
    switch (fromFinal) {
    case 0:
        return tr("Final");
    case 1:
        return tr("Semi-finals");
    case 2:
        return tr("Quarter-finals");
    default:
        return tr("Round of %1").arg(1 << (fromFinal + 1));
    }
}

QString TournamentController::stageName(const core::TournamentMatch &match) const
{
    if (match.stage == core::TournamentStage::Knockout) {
        return mTournament.getKnockoutRounds() - match.round == 0 ? tr("Final") : roundName(match.round);
    }
    if (mTournament.getSettings().format == core::TournamentFormat::League) {
        return tr("Matchday %1").arg(match.round);
    }
    return tr("Group %1 · Matchday %2").arg(QChar('A' + match.group)).arg(match.round);
}

QVariantMap TournamentController::describeMatch(const core::TournamentMatch &match) const
{
    return QVariantMap {
        { QStringLiteral("number"), match.number },
        { QStringLiteral("stage"), stageName(match) },
        { QStringLiteral("knockout"), match.stage == core::TournamentStage::Knockout },
        { QStringLiteral("group"), match.group },
        { QStringLiteral("round"), match.round },
        { QStringLiteral("nameA"), match.playerA >= 0 ? playerName(match.playerA) : QString() },
        { QStringLiteral("nameB"), match.playerB >= 0 ? playerName(match.playerB) : QString() },
        { QStringLiteral("scoreA"), match.scoreA },
        { QStringLiteral("scoreB"), match.scoreB },
        { QStringLiteral("done"), match.isDone() && !match.bye },
        { QStringLiteral("bye"), match.bye },
        { QStringLiteral("playable"), match.isPlayable() },
        { QStringLiteral("winnerSide"), !match.isDone() ? -1 : match.winner == match.playerA ? 0 : 1 },
    };
}

QVariantMap TournamentController::describe(const storage::StoredTournament &stored,
                                           const core::Tournament &tournament) const
{
    QString winnerName;
    if (tournament.isFinished()) {
        const auto winner = mDatabase ? mDatabase->getPlayer(stored.playerIds[tournament.getWinner()]) : std::nullopt;
        winnerName = winner ? QString::fromStdString(winner->name) : tr("(deleted)");
    }
    const QDateTime created = QDateTime::fromString(QString::fromStdString(stored.createdAt), Qt::ISODate);
    return QVariantMap {
        { QStringLiteral("id"), stored.id },
        { QStringLiteral("name"), QString::fromStdString(stored.name) },
        { QStringLiteral("format"), stored.format },
        { QStringLiteral("formatName"), formatName(stored.format) },
        { QStringLiteral("gameType"), static_cast<int>(stored.config.type) },
        { QStringLiteral("gameOptions"), GameController::configToMap(stored.config) },
        { QStringLiteral("playerCount"), static_cast<int>(stored.playerIds.size()) },
        { QStringLiteral("played"), tournament.getPlayedCount() },
        { QStringLiteral("total"), tournament.getTotalMatchCount() },
        { QStringLiteral("finished"), tournament.isFinished() },
        { QStringLiteral("winnerName"), winnerName },
        { QStringLiteral("createdAt"), created.toLocalTime().toString(QStringLiteral("dd.MM.yyyy")) },
    };
}

QVariantMap TournamentController::describeCurrent() const
{
    QVariantMap current = describe(mStored, mTournament);

    QVariantList groups;
    for (int group = 0; group < mTournament.getGroupCount(); ++group) {
        QVariantList table;
        int rank = 0;
        for (const core::TournamentStanding &standing : mTournament.getStandings(group)) {
            ++rank;
            table.append(QVariantMap {
                { QStringLiteral("rank"), rank },
                { QStringLiteral("name"), playerName(standing.player) },
                { QStringLiteral("played"), standing.played },
                { QStringLiteral("won"), standing.won },
                { QStringLiteral("lost"), standing.lost },
                { QStringLiteral("legsFor"), standing.legsFor },
                { QStringLiteral("legsAgainst"), standing.legsAgainst },
                { QStringLiteral("difference"), standing.legsFor - standing.legsAgainst },
                { QStringLiteral("points"), standing.points },
                { QStringLiteral("advances"), rank <= mTournament.getAdvancePerGroup()
                                                  || (mTournament.getAdvancePerGroup() == 0 && rank == 1) },
            });
        }
        groups.append(QVariantMap {
            { QStringLiteral("name"), mTournament.getGroupCount() > 1 ? tr("Group %1").arg(QChar('A' + group))
                                                                       : tr("Table") },
            { QStringLiteral("standings"), table },
        });
    }

    QVariantList groupMatches;
    QVariantList rounds;
    for (int round = 1; round <= mTournament.getKnockoutRounds(); ++round) {
        rounds.append(QVariantMap {
            { QStringLiteral("name"), roundName(round) },
            { QStringLiteral("matches"), QVariantList() },
        });
    }
    QVariantList nextMatches;
    for (const core::TournamentMatch &match : mTournament.getMatches()) {
        const QVariantMap described = describeMatch(match);
        if (match.stage == core::TournamentStage::Group) {
            groupMatches.append(described);
        } else {
            QVariantMap round = rounds[match.round - 1].toMap();
            QVariantList matches = round.value(QStringLiteral("matches")).toList();
            matches.append(described);
            round.insert(QStringLiteral("matches"), matches);
            rounds[match.round - 1] = round;
        }
        if (match.isPlayable()) {
            nextMatches.append(described);
        }
    }

    current.insert(QStringLiteral("groups"), groups);
    current.insert(QStringLiteral("groupMatches"), groupMatches);
    current.insert(QStringLiteral("rounds"), rounds);
    current.insert(QStringLiteral("nextMatches"), nextMatches);
    current.insert(QStringLiteral("groupStageFinished"), mTournament.isGroupStageFinished());
    current.insert(QStringLiteral("advancePerGroup"), mTournament.getAdvancePerGroup());
    return current;
}

QVariantMap TournamentController::getCurrent() const
{
    return mLoaded ? describeCurrent() : QVariantMap();
}

QVariantList TournamentController::getTournaments() const
{
    QVariantList list;
    if (!mDatabase) {
        return list;
    }
    for (const storage::StoredTournament &stored : mDatabase->getTournaments()) {
        core::Tournament tournament;
        if (rebuild(stored, tournament)) {
            list.append(describe(stored, tournament));
        }
    }
    return list;
}

QVariantList TournamentController::getHallOfFame() const
{
    QVariantList list;
    if (!mDatabase) {
        return list;
    }
    std::map<int, int> titles;
    for (const storage::StoredTournament &stored : mDatabase->getTournaments()) {
        if (stored.finished) {
            ++titles[stored.winnerPlayerId];
        }
    }
    std::vector<std::pair<int, int>> ranked(titles.begin(), titles.end());
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    for (const auto &[playerId, count] : ranked) {
        const auto player = mDatabase->getPlayer(playerId);
        list.append(QVariantMap {
            { QStringLiteral("name"), player ? QString::fromStdString(player->name) : tr("(deleted)") },
            { QStringLiteral("titles"), count },
        });
    }
    return list;
}

} // namespace dartomat::app
