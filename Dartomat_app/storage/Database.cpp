#include "storage/Database.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QStringList>
#include <atomic>

namespace dartomat::storage {

namespace {

std::atomic<int> gNextConnectionId{0};

// Bumped whenever the schema below changes shape. Version 1 databases are
// migrated in place (players and games are kept); anything else unknown is
// dropped and recreated.
//   1: X01 only
//   2: games.game_type and games.options (JSON with the game's options)
//   3: throws.source (DartSource)
//   4: tournaments, tournament_players, tournament_results
constexpr int kSchemaVersion = 4;

// The tournament tables (version 4), also added to older databases.
const QStringList &tournamentTableStatements()
{
    static const QStringList statements = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS tournaments ("
                        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                        "name TEXT NOT NULL,"
                        "created_at TEXT NOT NULL,"
                        "format INTEGER NOT NULL,"
                        "group_count INTEGER NOT NULL,"
                        "advance_per_group INTEGER NOT NULL,"
                        "game_type INTEGER NOT NULL,"
                        "starting_score INTEGER NOT NULL,"
                        "checkout_rule INTEGER NOT NULL,"
                        "legs_to_win_set INTEGER NOT NULL,"
                        "sets_to_win_match INTEGER NOT NULL,"
                        "options TEXT NOT NULL DEFAULT '',"
                        "winner_player_id INTEGER)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS tournament_players ("
                        "tournament_id INTEGER NOT NULL REFERENCES tournaments(id),"
                        "seed INTEGER NOT NULL,"
                        "player_id INTEGER NOT NULL REFERENCES players(id))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS tournament_results ("
                        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                        "tournament_id INTEGER NOT NULL REFERENCES tournaments(id),"
                        "match_number INTEGER NOT NULL,"
                        "winner_seed INTEGER NOT NULL,"
                        "score_a INTEGER NOT NULL,"
                        "score_b INTEGER NOT NULL,"
                        "game_id INTEGER)"),
    };
    return statements;
}

constexpr auto kGameColumns = "id, played_at, game_type, starting_score, checkout_rule, legs_to_win_set, "
                              "sets_to_win_match, winner_player_id, options";

// The options of the game that aren't columns of their own, as JSON. Only
// the ones the game uses are written.
QString encodeOptions(const core::GameConfig &config)
{
    QJsonObject json;
    switch (config.type) {
    case core::GameType::X01:
        json.insert(QStringLiteral("checkInRule"), static_cast<int>(config.checkInRule));
        break;
    case core::GameType::Cricket:
        json.insert(QStringLiteral("cricketMode"), static_cast<int>(config.cricketMode));
        break;
    case core::GameType::AroundTheClock:
        json.insert(QStringLiteral("aroundTheClockMode"), static_cast<int>(config.aroundTheClockMode));
        json.insert(QStringLiteral("aroundTheClockBull"), config.aroundTheClockBull);
        break;
    case core::GameType::Shanghai:
    case core::GameType::Highscore:
    case core::GameType::Checkout121:
        json.insert(QStringLiteral("rounds"), config.rounds);
        break;
    case core::GameType::Elimination:
        json.insert(QStringLiteral("targetScore"), config.targetScore);
        break;
    case core::GameType::Killer:
        json.insert(QStringLiteral("lives"), config.lives);
        break;
    case core::GameType::Splitscore:
    case core::GameType::Bobs27:
        break;
    }
    return QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));
}

void decodeOptions(const QString &text, core::GameConfig &config)
{
    const QJsonObject json = QJsonDocument::fromJson(text.toUtf8()).object();
    const core::GameConfig defaults;
    config.checkInRule = static_cast<core::CheckInRule>(
        json.value(QStringLiteral("checkInRule")).toInt(static_cast<int>(defaults.checkInRule)));
    config.cricketMode = static_cast<core::CricketMode>(
        json.value(QStringLiteral("cricketMode")).toInt(static_cast<int>(defaults.cricketMode)));
    config.aroundTheClockMode = static_cast<core::AroundTheClockMode>(
        json.value(QStringLiteral("aroundTheClockMode")).toInt(static_cast<int>(defaults.aroundTheClockMode)));
    config.aroundTheClockBull = json.value(QStringLiteral("aroundTheClockBull")).toBool(defaults.aroundTheClockBull);
    config.rounds = json.value(QStringLiteral("rounds")).toInt(defaults.rounds);
    config.targetScore = json.value(QStringLiteral("targetScore")).toInt(defaults.targetScore);
    config.lives = json.value(QStringLiteral("lives")).toInt(defaults.lives);
}

// Reads the columns of kGameColumns (in that order) of the current row.
void readGameColumns(const QSqlQuery &query, int &id, std::string &playedAt, core::GameConfig &config,
                     int &winnerPlayerId)
{
    id = query.value(0).toInt();
    playedAt = query.value(1).toString().toStdString();
    config.type = static_cast<core::GameType>(query.value(2).toInt());
    config.startingScore = query.value(3).toInt();
    config.checkoutRule = static_cast<core::CheckoutRule>(query.value(4).toInt());
    config.legsToWinSet = query.value(5).toInt();
    config.setsToWinMatch = query.value(6).toInt();
    winnerPlayerId = query.value(7).toInt();
    decodeOptions(query.value(8).toString(), config);
}

} // namespace

Database::Database()
    : mConnectionName("dartomat_db_" + std::to_string(gNextConnectionId++))
{
}

Database::~Database()
{
    close();
}

bool Database::open(const std::string &path)
{
    if (mDb.isOpen()) {
        close();
    }

    mDb = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QString::fromStdString(mConnectionName));
    mDb.setDatabaseName(QString::fromStdString(path));

    if (!mDb.open()) {
        return false;
    }

    if (!ensureSchema()) {
        mDb.close();
        return false;
    }

    return true;
}

void Database::close()
{
    if (mDb.isOpen()) {
        mDb.close();
    }

    // Release our handle on the named connection before removing it --
    // QSqlDatabase::removeDatabase() requires no QSqlDatabase referencing
    // it still be alive.
    mDb = QSqlDatabase();
    QSqlDatabase::removeDatabase(QString::fromStdString(mConnectionName));
}

bool Database::isOpen() const
{
    return mDb.isOpen();
}

bool Database::ensureSchema()
{
    QSqlQuery query(mDb);

    if (!query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS schema_info (version INTEGER NOT NULL)"))) {
        return false;
    }

    int storedVersion = -1;
    if (query.exec(QStringLiteral("SELECT version FROM schema_info LIMIT 1")) && query.next()) {
        storedVersion = query.value(0).toInt();
    }

    if (storedVersion == kSchemaVersion) {
        return true;
    }

    if (storedVersion >= 1 && storedVersion <= 3) {
        // The new columns' defaults describe the older games exactly: X01
        // only (1), where the darts came from unknown (1, 2); no
        // tournaments yet (1-3).
        mDb.transaction();
        bool migrated = true;
        if (storedVersion == 1) {
            migrated = query.exec(QStringLiteral("ALTER TABLE games ADD COLUMN game_type INTEGER NOT NULL DEFAULT 0"))
                && query.exec(QStringLiteral("ALTER TABLE games ADD COLUMN options TEXT NOT NULL DEFAULT ''"));
        }
        if (storedVersion <= 2) {
            migrated = migrated
                && query.exec(QStringLiteral("ALTER TABLE throws ADD COLUMN source INTEGER NOT NULL DEFAULT 0"));
        }
        for (const QString &statement : tournamentTableStatements()) {
            migrated = migrated && query.exec(statement);
        }
        migrated = migrated
            && query.exec(QStringLiteral("UPDATE schema_info SET version = %1").arg(kSchemaVersion));
        if (migrated && mDb.commit()) {
            return true;
        }
        mDb.rollback();
        return false;
    }

    static const QStringList kDropStatements = {
        QStringLiteral("DROP TABLE IF EXISTS tournament_results"),
        QStringLiteral("DROP TABLE IF EXISTS tournament_players"),
        QStringLiteral("DROP TABLE IF EXISTS tournaments"),
        QStringLiteral("DROP TABLE IF EXISTS throws"),
        QStringLiteral("DROP TABLE IF EXISTS game_players"),
        QStringLiteral("DROP TABLE IF EXISTS games"),
        QStringLiteral("DROP TABLE IF EXISTS players"),
        QStringLiteral("DROP TABLE IF EXISTS schema_info"),
    };
    for (const QString &statement : kDropStatements) {
        if (!query.exec(statement)) {
            return false;
        }
    }

    static const QStringList kCreateStatements = {
        QStringLiteral("CREATE TABLE schema_info (version INTEGER NOT NULL)"),
        QStringLiteral("CREATE TABLE players ("
                        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                        "name TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE games ("
                        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                        "played_at TEXT NOT NULL,"
                        "game_type INTEGER NOT NULL DEFAULT 0,"
                        "starting_score INTEGER NOT NULL,"
                        "checkout_rule INTEGER NOT NULL,"
                        "legs_to_win_set INTEGER NOT NULL,"
                        "sets_to_win_match INTEGER NOT NULL,"
                        "winner_player_id INTEGER NOT NULL REFERENCES players(id),"
                        "options TEXT NOT NULL DEFAULT '')"),
        QStringLiteral("CREATE TABLE game_players ("
                        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                        "game_id INTEGER NOT NULL REFERENCES games(id),"
                        "player_id INTEGER NOT NULL REFERENCES players(id),"
                        "player_order INTEGER NOT NULL,"
                        "sets_won INTEGER NOT NULL)"),
        QStringLiteral("CREATE TABLE throws ("
                        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                        "game_id INTEGER NOT NULL REFERENCES games(id),"
                        "player_id INTEGER NOT NULL REFERENCES players(id),"
                        "throw_order INTEGER NOT NULL,"
                        "set_number INTEGER NOT NULL,"
                        "leg_number INTEGER NOT NULL,"
                        "sector INTEGER NOT NULL,"
                        "ring INTEGER NOT NULL,"
                        "is_checkout_attempt INTEGER NOT NULL,"
                        "is_successful_checkout INTEGER NOT NULL,"
                        "source INTEGER NOT NULL DEFAULT 0)"),
    };
    for (const QString &statement : kCreateStatements + tournamentTableStatements()) {
        if (!query.exec(statement)) {
            return false;
        }
    }

    query.prepare(QStringLiteral("INSERT INTO schema_info (version) VALUES (?)"));
    query.addBindValue(kSchemaVersion);
    return query.exec();
}

int Database::addPlayer(const std::string &name)
{
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral("INSERT INTO players (name) VALUES (?)"));
    query.addBindValue(QString::fromStdString(name));

    if (!query.exec()) {
        return -1;
    }

    return query.lastInsertId().toInt();
}

bool Database::renamePlayer(int playerId, const std::string &newName)
{
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral("UPDATE players SET name = ? WHERE id = ?"));
    query.addBindValue(QString::fromStdString(newName));
    query.addBindValue(playerId);

    return query.exec() && query.numRowsAffected() > 0;
}

bool Database::removePlayer(int playerId)
{
    // Note: does not cascade or restrict-delete against existing games/
    // throws that reference this player id (SQLite doesn't enforce
    // foreign keys unless explicitly turned on). A removed player's past
    // games remain in history with a dangling player id.
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral("DELETE FROM players WHERE id = ?"));
    query.addBindValue(playerId);

    return query.exec() && query.numRowsAffected() > 0;
}

std::optional<StoredPlayer> Database::getPlayer(int playerId) const
{
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral("SELECT id, name FROM players WHERE id = ?"));
    query.addBindValue(playerId);

    if (!query.exec() || !query.next()) {
        return std::nullopt;
    }

    StoredPlayer player;
    player.id = query.value(0).toInt();
    player.name = query.value(1).toString().toStdString();
    return player;
}

std::vector<StoredPlayer> Database::getAllPlayers() const
{
    std::vector<StoredPlayer> players;

    QSqlQuery query(mDb);
    if (!query.exec(QStringLiteral("SELECT id, name FROM players ORDER BY name"))) {
        return players;
    }

    while (query.next()) {
        StoredPlayer player;
        player.id = query.value(0).toInt();
        player.name = query.value(1).toString().toStdString();
        players.push_back(player);
    }

    return players;
}

int Database::saveCompletedGame(const GameResult &result)
{
    if (!mDb.isOpen()) {
        return -1;
    }

    mDb.transaction();

    QSqlQuery gameQuery(mDb);
    gameQuery.prepare(QStringLiteral(
        "INSERT INTO games (played_at, game_type, starting_score, checkout_rule, legs_to_win_set, sets_to_win_match, "
        "winner_player_id, options) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    gameQuery.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    gameQuery.addBindValue(static_cast<int>(result.config.type));
    gameQuery.addBindValue(result.config.startingScore);
    gameQuery.addBindValue(static_cast<int>(result.config.checkoutRule));
    gameQuery.addBindValue(result.config.legsToWinSet);
    gameQuery.addBindValue(result.config.setsToWinMatch);
    gameQuery.addBindValue(result.winnerPlayerId);
    gameQuery.addBindValue(encodeOptions(result.config));

    if (!gameQuery.exec()) {
        mDb.rollback();
        return -1;
    }

    const int gameId = gameQuery.lastInsertId().toInt();

    for (std::size_t i = 0; i < result.playerIds.size(); ++i) {
        QSqlQuery playerQuery(mDb);
        playerQuery.prepare(QStringLiteral(
            "INSERT INTO game_players (game_id, player_id, player_order, sets_won) VALUES (?, ?, ?, ?)"));
        playerQuery.addBindValue(gameId);
        playerQuery.addBindValue(result.playerIds[i]);
        playerQuery.addBindValue(static_cast<int>(i));
        playerQuery.addBindValue(i < result.setsWonByPlayer.size() ? result.setsWonByPlayer[i] : 0);

        if (!playerQuery.exec()) {
            mDb.rollback();
            return -1;
        }
    }

    for (std::size_t i = 0; i < result.throws.size(); ++i) {
        const RecordedThrow &recordedThrow = result.throws[i];

        QSqlQuery throwQuery(mDb);
        throwQuery.prepare(QStringLiteral(
            "INSERT INTO throws (game_id, player_id, throw_order, set_number, leg_number, sector, ring, "
            "is_checkout_attempt, is_successful_checkout, source) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
        throwQuery.addBindValue(gameId);
        throwQuery.addBindValue(recordedThrow.playerId);
        throwQuery.addBindValue(static_cast<int>(i));
        throwQuery.addBindValue(recordedThrow.setNumber);
        throwQuery.addBindValue(recordedThrow.legNumber);
        throwQuery.addBindValue(recordedThrow.sector);
        throwQuery.addBindValue(static_cast<int>(recordedThrow.ring));
        throwQuery.addBindValue(recordedThrow.isCheckoutAttempt ? 1 : 0);
        throwQuery.addBindValue(recordedThrow.isSuccessfulCheckout ? 1 : 0);
        throwQuery.addBindValue(static_cast<int>(recordedThrow.source));

        if (!throwQuery.exec()) {
            mDb.rollback();
            return -1;
        }
    }

    if (!mDb.commit()) {
        mDb.rollback();
        return -1;
    }

    return gameId;
}

std::vector<GameSummary> Database::getGameHistory() const
{
    std::vector<GameSummary> summaries;

    QSqlQuery gameQuery(mDb);
    if (!gameQuery.exec(QStringLiteral("SELECT %1 FROM games ORDER BY played_at DESC, id DESC")
                            .arg(QLatin1StringView(kGameColumns)))) {
        return summaries;
    }

    while (gameQuery.next()) {
        GameSummary summary;
        readGameColumns(gameQuery, summary.id, summary.playedAt, summary.config, summary.winnerPlayerId);

        QSqlQuery playersQuery(mDb);
        playersQuery.prepare(QStringLiteral(
            "SELECT p.id, p.name, gp.sets_won FROM game_players gp "
            "JOIN players p ON p.id = gp.player_id "
            "WHERE gp.game_id = ? ORDER BY gp.player_order"));
        playersQuery.addBindValue(summary.id);
        playersQuery.exec();

        while (playersQuery.next()) {
            StoredPlayer player;
            player.id = playersQuery.value(0).toInt();
            player.name = playersQuery.value(1).toString().toStdString();
            summary.players.push_back(player);
            summary.setsWonByPlayer.push_back(playersQuery.value(2).toInt());
        }

        summaries.push_back(summary);
    }

    return summaries;
}

std::optional<GameResult> Database::getGameDetails(int gameId) const
{
    QSqlQuery gameQuery(mDb);
    gameQuery.prepare(QStringLiteral("SELECT %1 FROM games WHERE id = ?").arg(QLatin1StringView(kGameColumns)));
    gameQuery.addBindValue(gameId);

    if (!gameQuery.exec() || !gameQuery.next()) {
        return std::nullopt;
    }

    GameResult result;
    readGameColumns(gameQuery, result.id, result.playedAt, result.config, result.winnerPlayerId);

    QSqlQuery playersQuery(mDb);
    playersQuery.prepare(QStringLiteral("SELECT player_id, sets_won FROM game_players WHERE game_id = ? ORDER BY player_order"));
    playersQuery.addBindValue(gameId);
    playersQuery.exec();
    while (playersQuery.next()) {
        result.playerIds.push_back(playersQuery.value(0).toInt());
        result.setsWonByPlayer.push_back(playersQuery.value(1).toInt());
    }

    QSqlQuery throwsQuery(mDb);
    throwsQuery.prepare(QStringLiteral(
        "SELECT player_id, set_number, leg_number, sector, ring, is_checkout_attempt, is_successful_checkout, source "
        "FROM throws WHERE game_id = ? ORDER BY throw_order"));
    throwsQuery.addBindValue(gameId);
    throwsQuery.exec();
    while (throwsQuery.next()) {
        RecordedThrow recordedThrow;
        recordedThrow.playerId = throwsQuery.value(0).toInt();
        recordedThrow.setNumber = throwsQuery.value(1).toInt();
        recordedThrow.legNumber = throwsQuery.value(2).toInt();
        recordedThrow.sector = throwsQuery.value(3).toInt();
        recordedThrow.ring = static_cast<core::Ring>(throwsQuery.value(4).toInt());
        recordedThrow.isCheckoutAttempt = throwsQuery.value(5).toInt() != 0;
        recordedThrow.isSuccessfulCheckout = throwsQuery.value(6).toInt() != 0;
        const int source = throwsQuery.value(7).toInt();
        recordedThrow.source = source >= 0 && source <= static_cast<int>(DartSource::Manual)
            ? static_cast<DartSource>(source)
            : DartSource::Unknown;
        result.throws.push_back(recordedThrow);
    }

    return result;
}

Database::BoardAccuracy Database::getBoardAccuracy() const
{
    BoardAccuracy accuracy;
    QSqlQuery query(mDb);
    if (!query.exec(QStringLiteral("SELECT source, COUNT(*) FROM throws GROUP BY source"))) {
        return accuracy;
    }
    while (query.next()) {
        const int count = query.value(1).toInt();
        switch (static_cast<DartSource>(query.value(0).toInt())) {
        case DartSource::Board:
            accuracy.detected += count;
            break;
        case DartSource::Corrected:
            accuracy.corrected += count;
            break;
        default:
            break;
        }
    }
    return accuracy;
}

std::vector<GameResult> Database::getPlayerGames(int playerId) const
{
    std::vector<int> gameIds;
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral("SELECT DISTINCT game_id FROM game_players WHERE player_id = ? ORDER BY game_id"));
    query.addBindValue(playerId);
    if (query.exec()) {
        while (query.next()) {
            gameIds.push_back(query.value(0).toInt());
        }
    }

    std::vector<GameResult> games;
    for (const int gameId : gameIds) {
        if (auto game = getGameDetails(gameId)) {
            games.push_back(std::move(*game));
        }
    }
    return games;
}

PlayerStatistics Database::getPlayerStatistics(int playerId) const
{
    PlayerStatistics stats;

    QSqlQuery gamesQuery(mDb);
    gamesQuery.prepare(QStringLiteral(
        "SELECT COUNT(*), SUM(CASE WHEN g.winner_player_id = gp.player_id THEN 1 ELSE 0 END) "
        "FROM game_players gp JOIN games g ON g.id = gp.game_id WHERE gp.player_id = ?"));
    gamesQuery.addBindValue(playerId);
    if (gamesQuery.exec() && gamesQuery.next()) {
        stats.gamesPlayed = gamesQuery.value(0).toInt();
        stats.gamesWon = gamesQuery.value(1).toInt();
    }

    // Averages and checkouts only make sense for X01.
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral(
        "SELECT t.sector, t.ring, t.is_checkout_attempt, t.is_successful_checkout FROM throws t "
        "JOIN games g ON g.id = t.game_id WHERE t.player_id = ? AND g.game_type = ?"));
    query.addBindValue(playerId);
    query.addBindValue(static_cast<int>(core::GameType::X01));

    if (!query.exec()) {
        return stats;
    }

    while (query.next()) {
        const int sector = query.value(0).toInt();
        const core::Ring ring = static_cast<core::Ring>(query.value(1).toInt());
        const bool isCheckoutAttempt = query.value(2).toInt() != 0;
        const bool isSuccessfulCheckout = query.value(3).toInt() != 0;

        ++stats.totalThrows;
        stats.totalPoints += core::Dart(sector, ring).getPoints();

        if (isCheckoutAttempt) {
            ++stats.checkoutAttempts;
            if (isSuccessfulCheckout) {
                ++stats.successfulCheckouts;
            }
        }
    }

    if (stats.totalThrows > 0) {
        stats.threeDartAverage = (static_cast<double>(stats.totalPoints) / stats.totalThrows) * 3.0;
    }
    if (stats.checkoutAttempts > 0) {
        stats.checkoutPercentage = (static_cast<double>(stats.successfulCheckouts) / stats.checkoutAttempts) * 100.0;
    }

    return stats;
}

// --- Tournaments -------------------------------------------------------------

int Database::addTournament(const StoredTournament &tournament)
{
    if (!mDb.isOpen()) {
        return -1;
    }
    mDb.transaction();

    QSqlQuery query(mDb);
    query.prepare(QStringLiteral(
        "INSERT INTO tournaments (name, created_at, format, group_count, advance_per_group, game_type, "
        "starting_score, checkout_rule, legs_to_win_set, sets_to_win_match, options) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(QString::fromStdString(tournament.name));
    query.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    query.addBindValue(tournament.format);
    query.addBindValue(tournament.groupCount);
    query.addBindValue(tournament.advancePerGroup);
    query.addBindValue(static_cast<int>(tournament.config.type));
    query.addBindValue(tournament.config.startingScore);
    query.addBindValue(static_cast<int>(tournament.config.checkoutRule));
    query.addBindValue(tournament.config.legsToWinSet);
    query.addBindValue(tournament.config.setsToWinMatch);
    query.addBindValue(encodeOptions(tournament.config));
    if (!query.exec()) {
        mDb.rollback();
        return -1;
    }
    const int id = query.lastInsertId().toInt();

    for (std::size_t seed = 0; seed < tournament.playerIds.size(); ++seed) {
        QSqlQuery playerQuery(mDb);
        playerQuery.prepare(QStringLiteral(
            "INSERT INTO tournament_players (tournament_id, seed, player_id) VALUES (?, ?, ?)"));
        playerQuery.addBindValue(id);
        playerQuery.addBindValue(static_cast<int>(seed));
        playerQuery.addBindValue(tournament.playerIds[seed]);
        if (!playerQuery.exec()) {
            mDb.rollback();
            return -1;
        }
    }
    return mDb.commit() ? id : -1;
}

bool Database::addTournamentResult(int tournamentId, const StoredTournamentResult &result)
{
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral(
        "INSERT INTO tournament_results (tournament_id, match_number, winner_seed, score_a, score_b, game_id) "
        "VALUES (?, ?, ?, ?, ?, ?)"));
    query.addBindValue(tournamentId);
    query.addBindValue(result.matchNumber);
    query.addBindValue(result.winnerSeed);
    query.addBindValue(result.scoreA);
    query.addBindValue(result.scoreB);
    query.addBindValue(result.gameId >= 0 ? QVariant(result.gameId) : QVariant(QMetaType(QMetaType::Int)));
    return query.exec();
}

bool Database::setTournamentWinner(int tournamentId, int winnerPlayerId)
{
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral("UPDATE tournaments SET winner_player_id = ? WHERE id = ?"));
    query.addBindValue(winnerPlayerId);
    query.addBindValue(tournamentId);
    return query.exec() && query.numRowsAffected() > 0;
}

bool Database::removeTournament(int tournamentId)
{
    // The games played in it stay: they are normal games of the history.
    mDb.transaction();
    QSqlQuery query(mDb);
    bool removed = true;
    for (const QString &table : { QStringLiteral("tournament_results"), QStringLiteral("tournament_players") }) {
        query.prepare(QStringLiteral("DELETE FROM %1 WHERE tournament_id = ?").arg(table));
        query.addBindValue(tournamentId);
        removed = removed && query.exec();
    }
    query.prepare(QStringLiteral("DELETE FROM tournaments WHERE id = ?"));
    query.addBindValue(tournamentId);
    removed = removed && query.exec() && query.numRowsAffected() > 0;
    if (removed && mDb.commit()) {
        return true;
    }
    mDb.rollback();
    return false;
}

namespace {

constexpr auto kTournamentColumns = "id, name, created_at, format, group_count, advance_per_group, game_type, "
                                    "starting_score, checkout_rule, legs_to_win_set, sets_to_win_match, options, "
                                    "winner_player_id";

StoredTournament readTournament(const QSqlDatabase &db, const QSqlQuery &row)
{
    StoredTournament tournament;
    tournament.id = row.value(0).toInt();
    tournament.name = row.value(1).toString().toStdString();
    tournament.createdAt = row.value(2).toString().toStdString();
    tournament.format = row.value(3).toInt();
    tournament.groupCount = row.value(4).toInt();
    tournament.advancePerGroup = row.value(5).toInt();
    tournament.config.type = static_cast<core::GameType>(row.value(6).toInt());
    tournament.config.startingScore = row.value(7).toInt();
    tournament.config.checkoutRule = static_cast<core::CheckoutRule>(row.value(8).toInt());
    tournament.config.legsToWinSet = row.value(9).toInt();
    tournament.config.setsToWinMatch = row.value(10).toInt();
    decodeOptions(row.value(11).toString(), tournament.config);
    tournament.finished = !row.value(12).isNull();
    tournament.winnerPlayerId = tournament.finished ? row.value(12).toInt() : -1;

    QSqlQuery players(db);
    players.prepare(QStringLiteral("SELECT player_id FROM tournament_players WHERE tournament_id = ? ORDER BY seed"));
    players.addBindValue(tournament.id);
    players.exec();
    while (players.next()) {
        tournament.playerIds.push_back(players.value(0).toInt());
    }

    QSqlQuery results(db);
    results.prepare(QStringLiteral(
        "SELECT match_number, winner_seed, score_a, score_b, game_id FROM tournament_results "
        "WHERE tournament_id = ? ORDER BY id"));
    results.addBindValue(tournament.id);
    results.exec();
    while (results.next()) {
        StoredTournamentResult result;
        result.matchNumber = results.value(0).toInt();
        result.winnerSeed = results.value(1).toInt();
        result.scoreA = results.value(2).toInt();
        result.scoreB = results.value(3).toInt();
        result.gameId = results.value(4).isNull() ? -1 : results.value(4).toInt();
        tournament.results.push_back(result);
    }
    return tournament;
}

} // namespace

std::optional<StoredTournament> Database::getTournament(int tournamentId) const
{
    QSqlQuery query(mDb);
    query.prepare(QStringLiteral("SELECT %1 FROM tournaments WHERE id = ?").arg(QLatin1StringView(kTournamentColumns)));
    query.addBindValue(tournamentId);
    if (!query.exec() || !query.next()) {
        return std::nullopt;
    }
    return readTournament(mDb, query);
}

std::vector<StoredTournament> Database::getTournaments() const
{
    std::vector<StoredTournament> tournaments;
    QSqlQuery query(mDb);
    if (!query.exec(QStringLiteral("SELECT %1 FROM tournaments ORDER BY id DESC").arg(QLatin1StringView(kTournamentColumns)))) {
        return tournaments;
    }
    while (query.next()) {
        tournaments.push_back(readTournament(mDb, query));
    }
    return tournaments;
}

} // namespace dartomat::storage