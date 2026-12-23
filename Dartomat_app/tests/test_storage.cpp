// Unit tests for storage/Database. Plain executable, registered with
// CTest -- no external test framework. Needs a QCoreApplication so Qt's
// SQLite plugin loads correctly.

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringList>
#include <QString>
#include <iostream>
#include <string>

#include "core/game/Dart.h"
#include "core/game/GameEngine.h"
#include "core/game/GameState.h"
#include "storage/Database.h"

using namespace dartomat::core;
using namespace dartomat::storage;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

void testOpenCloseInMemory()
{
    Database db;
    expect(!db.isOpen(), "a fresh Database starts closed");

    expect(db.open(":memory:"), "opening an in-memory database succeeds");
    expect(db.isOpen(), "isOpen() is true after a successful open");

    db.close();
    expect(!db.isOpen(), "isOpen() is false after close()");
}

void testPlayerCrud()
{
    Database db;
    db.open(":memory:");

    const int aliceId = db.addPlayer("Alice");
    const int bobId = db.addPlayer("Bob");
    expect(aliceId != -1 && bobId != -1 && aliceId != bobId, "adding players returns distinct ids");

    auto alice = db.getPlayer(aliceId);
    expect(alice.has_value() && alice->name == "Alice", "getPlayer returns the player just added");

    expect(!db.getPlayer(9999).has_value(), "getPlayer returns nothing for an unknown id");

    expect(db.renamePlayer(aliceId, "Alicia"), "renamePlayer succeeds for an existing player");
    alice = db.getPlayer(aliceId);
    expect(alice.has_value() && alice->name == "Alicia", "renamePlayer actually changed the stored name");
    expect(!db.renamePlayer(9999, "Nobody"), "renamePlayer fails for an unknown id");

    const auto allPlayers = db.getAllPlayers();
    expect(allPlayers.size() == 2, "getAllPlayers returns every added player");

    expect(db.removePlayer(bobId), "removePlayer succeeds for an existing player");
    expect(db.getAllPlayers().size() == 1, "removePlayer actually removed the player");
    expect(!db.removePlayer(9999), "removePlayer fails for an unknown id");
}

GameResult buildSampleGame(int aliceId, int bobId)
{
    GameResult result;
    result.config.startingScore = 501;
    result.config.checkoutRule = CheckoutRule::DoubleOut;
    result.config.legsToWinSet = 3;
    result.config.setsToWinMatch = 1;
    result.playerIds = {aliceId, bobId};
    result.setsWonByPlayer = {1, 0};
    result.winnerPlayerId = aliceId;

    RecordedThrow t1;
    t1.playerId = aliceId;
    t1.setNumber = 1;
    t1.legNumber = 1;
    t1.sector = 20;
    t1.ring = Ring::Treble;
    result.throws.push_back(t1);

    RecordedThrow t2;
    t2.playerId = bobId;
    t2.setNumber = 1;
    t2.legNumber = 1;
    t2.sector = 19;
    t2.ring = Ring::Single;
    result.throws.push_back(t2);

    RecordedThrow t3; // Alice's winning checkout
    t3.playerId = aliceId;
    t3.setNumber = 1;
    t3.legNumber = 1;
    t3.sector = 20;
    t3.ring = Ring::Double;
    t3.isCheckoutAttempt = true;
    t3.isSuccessfulCheckout = true;
    result.throws.push_back(t3);

    return result;
}

void testSaveAndRetrieveGame()
{
    Database db;
    db.open(":memory:");

    const int aliceId = db.addPlayer("Alice");
    const int bobId = db.addPlayer("Bob");

    const GameResult sample = buildSampleGame(aliceId, bobId);
    const int gameId = db.saveCompletedGame(sample);
    expect(gameId != -1, "saving a completed game succeeds");

    const auto details = db.getGameDetails(gameId);
    expect(details.has_value(), "getGameDetails finds the saved game");
    expect(details->config.startingScore == 501, "saved starting score round-trips");
    expect(details->config.checkoutRule == CheckoutRule::DoubleOut, "saved checkout rule round-trips");
    expect(details->winnerPlayerId == aliceId, "saved winner round-trips");
    expect(details->playerIds.size() == 2, "saved player list round-trips");
    expect(details->throws.size() == 3, "all three saved throws round-trip");
    expect(details->throws[0].sector == 20 && details->throws[0].ring == Ring::Treble,
           "throw order and fields round-trip correctly");
    expect(details->throws[2].isSuccessfulCheckout, "the checkout flag round-trips");

    expect(!db.getGameDetails(9999).has_value(), "getGameDetails returns nothing for an unknown game id");

    const auto history = db.getGameHistory();
    expect(history.size() == 1, "getGameHistory lists the saved game");
    expect(history[0].players.size() == 2, "history entries include resolved player names");
    expect(history[0].players[0].name == "Alice", "history preserves player order");
}

void testPlayerStatistics()
{
    Database db;
    db.open(":memory:");

    const int aliceId = db.addPlayer("Alice");
    const int bobId = db.addPlayer("Bob");
    db.saveCompletedGame(buildSampleGame(aliceId, bobId));

    const PlayerStatistics aliceStats = db.getPlayerStatistics(aliceId);
    // Alice threw treble 20 (60) and a successful double 20 checkout (40):
    // total 100 points over 2 darts -> average (100 / 2) * 3 = 150.
    expect(aliceStats.totalThrows == 2, "Alice's throw count is correct");
    expect(aliceStats.totalPoints == 100, "Alice's total points are correct");
    expect(aliceStats.threeDartAverage == 150.0, "Alice's three-dart average is computed correctly");
    expect(aliceStats.checkoutAttempts == 1 && aliceStats.successfulCheckouts == 1,
           "Alice's checkout attempt/success counts are correct");
    expect(aliceStats.checkoutPercentage == 100.0, "Alice's checkout percentage is correct");

    const PlayerStatistics bobStats = db.getPlayerStatistics(bobId);
    expect(bobStats.checkoutAttempts == 0, "Bob made no checkout attempts");
    expect(bobStats.checkoutPercentage == 0.0, "checkout percentage is 0, not NaN, with no attempts");

    const PlayerStatistics unknownStats = db.getPlayerStatistics(9999);
    expect(unknownStats.totalThrows == 0 && unknownStats.threeDartAverage == 0.0,
           "statistics for a player with no throws are all zero, not garbage");
}

void testDataPersistsAcrossReopen()
{
    const QString path = QDir::tempPath() + QStringLiteral("/dartomat_test_storage_%1.sqlite").arg(QCoreApplication::applicationPid());
    QFile::remove(path);

    {
        Database db;
        expect(db.open(path.toStdString()), "opening a file-backed database succeeds");
        db.addPlayer("Alice");
    }

    {
        Database db;
        db.open(path.toStdString());
        const auto players = db.getAllPlayers();
        expect(players.size() == 1 && players[0].name == "Alice", "data survives closing and reopening the same file");
    }

    QFile::remove(path);
}

void testOtherGamesRoundTrip()
{
    Database db;
    db.open(":memory:");
    const int aliceId = db.addPlayer("Alice");
    const int bobId = db.addPlayer("Bob");

    GameResult cricket = buildSampleGame(aliceId, bobId);
    cricket.config.type = GameType::Cricket;
    cricket.config.cricketMode = CricketMode::CutThroat;
    const int cricketId = db.saveCompletedGame(cricket);

    GameResult clock = buildSampleGame(aliceId, bobId);
    clock.config.type = GameType::AroundTheClock;
    clock.config.aroundTheClockMode = AroundTheClockMode::Trebles;
    clock.config.aroundTheClockBull = false;
    clock.winnerPlayerId = bobId;
    const int clockId = db.saveCompletedGame(clock);

    GameResult killer = buildSampleGame(aliceId, bobId);
    killer.config.type = GameType::Killer;
    killer.config.lives = 5;
    const int killerId = db.saveCompletedGame(killer);

    GameResult x01 = buildSampleGame(aliceId, bobId);
    x01.config.checkInRule = CheckInRule::DoubleIn;
    x01.config.startingScore = 701;
    const int x01Id = db.saveCompletedGame(x01);

    const auto cricketBack = db.getGameDetails(cricketId);
    expect(cricketBack && cricketBack->config.type == GameType::Cricket, "the game type round-trips");
    expect(cricketBack && cricketBack->config.cricketMode == CricketMode::CutThroat, "the cricket mode round-trips");
    const auto clockBack = db.getGameDetails(clockId);
    expect(clockBack && clockBack->config.aroundTheClockMode == AroundTheClockMode::Trebles
               && !clockBack->config.aroundTheClockBull,
           "the around-the-clock options round-trip");
    const auto killerBack = db.getGameDetails(killerId);
    expect(killerBack && killerBack->config.lives == 5, "the killer lives round-trip");
    const auto x01Back = db.getGameDetails(x01Id);
    expect(x01Back && x01Back->config.checkInRule == CheckInRule::DoubleIn && x01Back->config.startingScore == 701,
           "the X01 check-in rule and starting score round-trip");

    const auto history = db.getGameHistory();
    expect(history.size() == 4, "all four games are in the history");
    expect(history.size() == 4 && history[0].config.type == GameType::X01 && history[3].config.type == GameType::Cricket,
           "newest first, with their game types");

    // Only the X01 game's 3 throws count for the average; every game counts as played.
    const PlayerStatistics alice = db.getPlayerStatistics(aliceId);
    expect(alice.totalThrows == 2, "only X01 throws count for the averages");
    expect(alice.gamesPlayed == 4 && alice.gamesWon == 3, "games played and won count every game type");
    const PlayerStatistics bob = db.getPlayerStatistics(bobId);
    expect(bob.gamesPlayed == 4 && bob.gamesWon == 1, "Bob won the around-the-clock game");
}

void testMigrationFromVersion1()
{
    const QString path = QDir::tempPath() + QStringLiteral("/dartomat_test_migration_%1.sqlite").arg(QCoreApplication::applicationPid());
    QFile::remove(path);

    {
        // A database as the X01-only app (schema 1) left it.
        QSqlDatabase old = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("v1"));
        old.setDatabaseName(path);
        old.open();
        QSqlQuery query(old);
        const QStringList statements = {
            QStringLiteral("CREATE TABLE schema_info (version INTEGER NOT NULL)"),
            QStringLiteral("INSERT INTO schema_info (version) VALUES (1)"),
            QStringLiteral("CREATE TABLE players (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL)"),
            QStringLiteral("INSERT INTO players (name) VALUES ('Alice')"),
            QStringLiteral("CREATE TABLE games (id INTEGER PRIMARY KEY AUTOINCREMENT, played_at TEXT NOT NULL,"
                           "starting_score INTEGER NOT NULL, checkout_rule INTEGER NOT NULL,"
                           "legs_to_win_set INTEGER NOT NULL, sets_to_win_match INTEGER NOT NULL,"
                           "winner_player_id INTEGER NOT NULL)"),
            QStringLiteral("INSERT INTO games (played_at, starting_score, checkout_rule, legs_to_win_set,"
                           "sets_to_win_match, winner_player_id) VALUES ('2026-12-01T20:00:00Z', 301, 2, 3, 1, 1)"),
            QStringLiteral("CREATE TABLE game_players (id INTEGER PRIMARY KEY AUTOINCREMENT, game_id INTEGER NOT NULL,"
                           "player_id INTEGER NOT NULL, player_order INTEGER NOT NULL, sets_won INTEGER NOT NULL)"),
            QStringLiteral("INSERT INTO game_players (game_id, player_id, player_order, sets_won) VALUES (1, 1, 0, 1)"),
            QStringLiteral("CREATE TABLE throws (id INTEGER PRIMARY KEY AUTOINCREMENT, game_id INTEGER NOT NULL,"
                           "player_id INTEGER NOT NULL, throw_order INTEGER NOT NULL, set_number INTEGER NOT NULL,"
                           "leg_number INTEGER NOT NULL, sector INTEGER NOT NULL, ring INTEGER NOT NULL,"
                           "is_checkout_attempt INTEGER NOT NULL, is_successful_checkout INTEGER NOT NULL)"),
            QStringLiteral("INSERT INTO throws (game_id, player_id, throw_order, set_number, leg_number, sector, ring,"
                           "is_checkout_attempt, is_successful_checkout) VALUES (1, 1, 0, 1, 1, 20, 3, 0, 0)"),
        };
        for (const QString &statement : statements) {
            expect(query.exec(statement), "building the version 1 database: " + statement.left(40).toStdString());
        }
        old.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("v1"));

    {
        Database db;
        expect(db.open(path.toStdString()), "a version 1 database opens");
        const auto players = db.getAllPlayers();
        expect(players.size() == 1 && players[0].name == "Alice", "the migration keeps the players");
        const auto history = db.getGameHistory();
        expect(history.size() == 1, "the migration keeps the games");
        expect(history.size() == 1 && history[0].config.type == GameType::X01 && history[0].config.startingScore == 301
                   && history[0].config.checkInRule == CheckInRule::StraightIn,
               "old games become X01 with straight in");
        const PlayerStatistics stats = db.getPlayerStatistics(players[0].id);
        expect(stats.totalThrows == 1 && stats.totalPoints == 60 && stats.gamesWon == 1, "old throws still count");
        const auto details = db.getGameDetails(history[0].id);
        expect(details && details->throws.size() == 1 && details->throws[0].source == DartSource::Unknown,
               "where old darts came from is unknown");
        const Database::BoardAccuracy accuracy = db.getBoardAccuracy();
        expect(accuracy.detected == 0 && accuracy.corrected == 0, "so they don't count for the board's accuracy");
    }
    {
        Database db;
        expect(db.open(path.toStdString()) && db.getAllPlayers().size() == 1, "the migrated database opens again");
    }

    QFile::remove(path);
}

void testMigrationFromVersion2()
{
    const QString path = QDir::tempPath() + QStringLiteral("/dartomat_test_migration2_%1.sqlite").arg(QCoreApplication::applicationPid());
    QFile::remove(path);
    {
        Database db; // a current one, then made to look like version 2
        db.open(path.toStdString());
        const int alice = db.addPlayer("Alice");
        GameResult result;
        result.config.type = GameType::Highscore;
        result.playerIds = { alice };
        result.setsWonByPlayer = { 1 };
        result.winnerPlayerId = alice;
        RecordedThrow dart;
        dart.playerId = alice;
        dart.setNumber = 1;
        dart.legNumber = 1;
        dart.sector = 20;
        dart.ring = Ring::Treble;
        result.throws = { dart };
        expect(db.saveCompletedGame(result) > 0, "version 2: a game saved");
    }
    {
        QSqlDatabase old = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("v2"));
        old.setDatabaseName(path);
        old.open();
        QSqlQuery query(old);
        expect(query.exec(QStringLiteral("ALTER TABLE throws DROP COLUMN source"))
                   && query.exec(QStringLiteral("DROP TABLE tournament_results"))
                   && query.exec(QStringLiteral("DROP TABLE tournament_players"))
                   && query.exec(QStringLiteral("DROP TABLE tournaments"))
                   && query.exec(QStringLiteral("UPDATE schema_info SET version = 2")),
               "version 2: the source column taken out");
        old.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("v2"));
    {
        Database db;
        expect(db.open(path.toStdString()), "a version 2 database opens");
        const auto history = db.getGameHistory();
        expect(history.size() == 1 && history[0].config.type == GameType::Highscore, "the migration keeps the games");
        const auto details = db.getGameDetails(history[0].id);
        expect(details && details->throws.size() == 1 && details->throws[0].source == DartSource::Unknown,
               "and the throws, source unknown");
        StoredTournament tournament;
        tournament.name = "Cup";
        tournament.playerIds = { db.getAllPlayers().front().id };
        expect(db.addTournament(tournament) > 0, "a migrated database takes tournaments");
    }
    QFile::remove(path);
}

void testMigrationFromVersion3()
{
    const QString path = QDir::tempPath() + QStringLiteral("/dartomat_test_migration3_%1.sqlite").arg(QCoreApplication::applicationPid());
    QFile::remove(path);
    {
        Database db;
        db.open(path.toStdString());
        db.addPlayer("Alice");
    }
    {
        QSqlDatabase old = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("v3"));
        old.setDatabaseName(path);
        old.open();
        QSqlQuery query(old);
        expect(query.exec(QStringLiteral("DROP TABLE tournament_results"))
                   && query.exec(QStringLiteral("DROP TABLE tournament_players"))
                   && query.exec(QStringLiteral("DROP TABLE tournaments"))
                   && query.exec(QStringLiteral("UPDATE schema_info SET version = 3")),
               "version 3: no tournament tables");
        old.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("v3"));
    {
        Database db;
        expect(db.open(path.toStdString()), "a version 3 database opens");
        expect(db.getAllPlayers().size() == 1, "the migration keeps the players");
        expect(db.getTournaments().empty(), "no tournaments yet");
        StoredTournament tournament;
        tournament.name = "Cup";
        tournament.playerIds = { db.getAllPlayers().front().id };
        expect(db.addTournament(tournament) > 0, "and tournaments can be added");
    }
    QFile::remove(path);
}

void testTournamentRoundTrip()
{
    Database db;
    db.open(":memory:");
    const int alice = db.addPlayer("Alice");
    const int bob = db.addPlayer("Bob");
    const int carol = db.addPlayer("Carol");

    StoredTournament tournament;
    tournament.name = "Christmas Cup";
    tournament.format = 2;
    tournament.groupCount = 2;
    tournament.advancePerGroup = 1;
    tournament.config.type = GameType::Cricket;
    tournament.config.cricketMode = CricketMode::CutThroat;
    tournament.config.legsToWinSet = 3;
    tournament.playerIds = { carol, alice, bob };
    const int id = db.addTournament(tournament);
    expect(id > 0, "a tournament is added");

    expect(db.addTournamentResult(id, { 2, 1, 3, 1, 17 }), "a result is added");
    expect(db.addTournamentResult(id, { 0, 0, 0, 3, -1 }), "a result without a game is added");

    auto stored = db.getTournament(id);
    expect(stored.has_value(), "the tournament is read back");
    expect(stored->name == "Christmas Cup" && stored->format == 2 && stored->groupCount == 2
               && stored->advancePerGroup == 1,
           "name and format");
    expect(stored->config.type == GameType::Cricket && stored->config.cricketMode == CricketMode::CutThroat
               && stored->config.legsToWinSet == 3,
           "the game and its options");
    expect(stored->playerIds == std::vector<int>({ carol, alice, bob }), "players in seed order");
    expect(stored->results.size() == 2 && stored->results[0].matchNumber == 2 && stored->results[0].gameId == 17
               && stored->results[1].matchNumber == 0 && stored->results[1].gameId == -1
               && stored->results[1].scoreB == 3,
           "results in the order they were recorded");
    expect(!stored->finished && stored->winnerPlayerId == -1, "not finished yet");

    expect(db.setTournamentWinner(id, alice), "the winner is set");
    stored = db.getTournament(id);
    expect(stored->finished && stored->winnerPlayerId == alice, "finished, with its winner");

    StoredTournament second;
    second.name = "Second";
    second.playerIds = { alice, bob, carol };
    const int secondId = db.addTournament(second);
    const auto all = db.getTournaments();
    expect(all.size() == 2 && all[0].id == secondId, "newest first");

    expect(db.removeTournament(id), "a tournament is removed");
    expect(!db.getTournament(id).has_value() && db.getTournaments().size() == 1, "and gone");
    expect(!db.removeTournament(id), "not twice");
}

void testDartSourcesAndBoardAccuracy()
{
    Database db;
    db.open(":memory:");
    const int alice = db.addPlayer("Alice");
    GameResult result;
    result.config.type = GameType::Highscore;
    result.playerIds = { alice };
    result.setsWonByPlayer = { 1 };
    result.winnerPlayerId = alice;
    const DartSource sources[] = { DartSource::Board, DartSource::Board, DartSource::Board, DartSource::Corrected,
                                   DartSource::Manual, DartSource::Unknown };
    for (const DartSource source : sources) {
        RecordedThrow dart;
        dart.playerId = alice;
        dart.setNumber = 1;
        dart.legNumber = 1;
        dart.sector = 20;
        dart.ring = Ring::Single;
        dart.source = source;
        result.throws.push_back(dart);
    }
    const int id = db.saveCompletedGame(result);
    const auto details = db.getGameDetails(id);
    expect(details && details->throws.size() == 6 && details->throws[3].source == DartSource::Corrected
               && details->throws[4].source == DartSource::Manual,
           "where each dart came from is saved");
    const Database::BoardAccuracy accuracy = db.getBoardAccuracy();
    expect(accuracy.detected == 3 && accuracy.corrected == 1,
           "the board got 3 right and 1 wrong; darts without a board don't count");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testOpenCloseInMemory();
    testPlayerCrud();
    testSaveAndRetrieveGame();
    testPlayerStatistics();
    testOtherGamesRoundTrip();
    testMigrationFromVersion1();
    testMigrationFromVersion2();
    testMigrationFromVersion3();
    testTournamentRoundTrip();
    testDartSourcesAndBoardAccuracy();
    testDataPersistsAcrossReopen();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}