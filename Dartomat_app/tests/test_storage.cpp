// Unit tests for storage/Database. Plain executable, registered with
// CTest -- no external test framework. Needs a QCoreApplication so Qt's
// SQLite plugin loads correctly.

#include <QCoreApplication>
#include <QDir>
#include <QFile>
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

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testOpenCloseInMemory();
    testPlayerCrud();
    testSaveAndRetrieveGame();
    testPlayerStatistics();
    testDataPersistsAcrossReopen();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}