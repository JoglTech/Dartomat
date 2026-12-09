// End-to-end test of the board path, wired exactly like app/main.cpp:
// simulated board -> chunked bytes -> DeviceManager (reassembly, decoding)
// -> GameController (validation, rules, turn hand-over via TAKEOUT)
// -> confirm -> Database -> statistics. No UI, no Bluetooth hardware.

#include <QCoreApplication>
#include <iostream>
#include <string>

#include "app/controllers/GameController.h"
#include "device/DeviceManager.h"
#include "device/SimulatedBoard.h"
#include "storage/Database.h"
#include "tests/TestWait.h"

using namespace dartomat;
using app::GameController;
using core::Ring;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

int scoreOf(const GameController &game, int playerIndex)
{
    return game.getPlayers()[playerIndex].toMap().value("score").toInt();
}

void testFullMatchFromTheBoard()
{
    storage::Database db;
    db.open(":memory:");
    const int alice = db.addPlayer("Alice");
    const int bob = db.addPlayer("Bob");

    GameController game(&db);
    auto *board = new device::SimulatedBoard;
    device::DeviceManager devices({ board });

    // Same wiring as main.cpp (through DeviceController there).
    QObject::connect(&devices, &device::DeviceManager::hitReceived, &game,
                     [&game](int sector, Ring ring) { game.recordHit(sector, static_cast<int>(ring)); });
    QObject::connect(&devices, &device::DeviceManager::takeoutReceived, &game, &GameController::handleBoardTakeout);

    board->setEnabled(true);
    devices.connectToDevice(device::SimulatedBoard::deviceInfo());
    expect(waitFor([&] { return devices.getConnectionState() == device::DeviceConnectionState::Connected; }),
           "board connects");

    // 101, double out, one leg.
    expect(game.startGame({ alice, bob }, 101, static_cast<int>(GameController::CheckoutRule::DoubleOut), 1, 1),
           "game starts");

    // Alice: T20, S1 -> 40, and a dart the board saw as impossible.
    board->simulateHit(20, Ring::Treble);
    board->simulateHit(1, Ring::Single);
    board->simulateHit(21, Ring::Single); // invalid sector -> rejected, not counted
    expect(scoreOf(game, 0) == 40, "board hits score; the invalid one is rejected");
    expect(game.getDartsThrownInTurn() == 2, "the rejected hit used no dart");

    board->simulateTakeout(); // third dart bounced out unseen
    expect(game.getCurrentPlayerIndex() == 1, "TAKEOUT passes the turn to Bob");

    // Bob: 3 darts, then extra noise while pulling, then takeout.
    board->simulateHit(19, Ring::Treble);
    board->simulateHit(19, Ring::Single);
    board->simulateHit(5, Ring::Single);
    expect(game.isTurnComplete(), "Bob's turn is complete after 3 darts");
    board->simulateHit(20, Ring::Single); // detected while pulling the darts
    expect(scoreOf(game, 1) == 20, "hits during the takeout don't count");
    board->simulateTakeout();
    expect(game.getCurrentPlayerIndex() == 0, "back to Alice");

    // Alice busts (40 -> 20 -> 1), then pulls.
    board->simulateHit(20, Ring::Single);
    board->simulateHit(19, Ring::Single);
    expect(game.isTurnBust() && scoreOf(game, 0) == 40, "bust from the board reverts the whole turn");
    board->simulateTakeout();

    // Bob checks out with D10.
    board->simulateHit(10, Ring::Double);
    expect(game.isAwaitingConfirmation(), "Bob's checkout waits for confirmation");
    board->simulateTakeout(); // pulling the darts doesn't confirm anything
    expect(game.isAwaitingConfirmation(), "takeout doesn't confirm the result");

    expect(game.confirmMatchResult(), "result is confirmed and saved");

    const auto history = db.getGameHistory();
    expect(history.size() == 1 && history.front().winnerPlayerId == bob, "the match is in the history with Bob as winner");

    const auto bobStats = db.getPlayerStatistics(bob);
    expect(bobStats.totalThrows == 4 && bobStats.successfulCheckouts == 1, "Bob's darts and checkout are in his stats");

    const auto aliceStats = db.getPlayerStatistics(alice);
    // T20, S1, filled-in miss, S20, S19 (the bust turn still counts as darts thrown)
    expect(aliceStats.totalThrows == 5, "Alice's darts including the filled-in miss are stored");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testFullMatchFromTheBoard();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All tests passed.\n";
    return 0;
}
