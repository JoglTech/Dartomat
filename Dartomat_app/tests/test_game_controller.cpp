// Unit tests for app/controllers/GameController: hit validation, the
// match-wide throw log and checkout flags, and the confirm-then-save flow.
// Plain executable, registered with CTest -- no external test framework.
// Uses an in-memory Database; needs a QCoreApplication for Qt's SQLite
// plugin.

#include <QCoreApplication>
#include <QVariantList>
#include <QVariantMap>
#include <iostream>
#include <string>

#include "app/controllers/GameController.h"
#include "storage/Database.h"

using namespace dartomat;
using app::GameController;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

constexpr int kSingle = static_cast<int>(GameController::Ring::Single);
constexpr int kDouble = static_cast<int>(GameController::Ring::Double);
constexpr int kTreble = static_cast<int>(GameController::Ring::Treble);
constexpr int kDoubleOut = static_cast<int>(GameController::CheckoutRule::DoubleOut);

struct Fixture
{
    storage::Database db;
    int alice = -1;
    int bob = -1;

    Fixture()
    {
        db.open(":memory:");
        alice = db.addPlayer("Alice");
        bob = db.addPlayer("Bob");
    }
};

void testStartGameValidation()
{
    Fixture f;
    GameController controller(&f.db);

    expect(!controller.startGame({}, 501, kDoubleOut, 1, 1), "empty line-up is rejected");
    expect(!controller.startGame({ f.alice, f.alice }, 501, kDoubleOut, 1, 1), "duplicate players are rejected");
    expect(!controller.startGame({ f.alice, 9999 }, 501, kDoubleOut, 1, 1), "unknown player ids are rejected");
    expect(!controller.startGame({ f.alice }, 1, kDoubleOut, 1, 1), "starting score below 2 is rejected");
    expect(!controller.startGame({ f.alice }, 501, 42, 1, 1), "unknown checkout rule is rejected");
    expect(!controller.startGame({ f.alice }, 501, kDoubleOut, 0, 1), "zero legs per set is rejected");
    expect(controller.getState() == GameController::GameState::NotStarted, "rejected starts leave the controller untouched");

    expect(controller.startGame({ f.bob, f.alice }, 501, kDoubleOut, 1, 1), "valid line-up starts a game");
    expect(controller.getState() == GameController::GameState::InProgress, "state is InProgress after start");
    const QVariantList players = controller.getPlayers();
    expect(players.size() == 2, "both players are exposed");
    expect(players[0].toMap().value("name").toString() == "Bob", "throwing order follows the given id order");
    expect(players[0].toMap().value("storageId").toInt() == f.bob, "storage id is exposed per player");
}

void testInvalidAndIgnoredHits()
{
    Fixture f;
    GameController controller(&f.db);

    int invalidCount = 0;
    QObject::connect(&controller, &GameController::invalidHit, [&](int, int) { ++invalidCount; });

    controller.recordHit(20, kSingle); // no game yet
    expect(invalidCount == 0 && !controller.canUndo(), "hits before a game starts are silently ignored");

    controller.startGame({ f.alice }, 501, kDoubleOut, 1, 1);
    controller.recordHit(21, kSingle);
    controller.recordHit(20, 99);
    expect(invalidCount == 2, "impossible hits emit invalidHit");
    expect(controller.getPlayers()[0].toMap().value("score").toInt() == 501, "invalid hits don't score");
    expect(!controller.canUndo(), "invalid hits aren't recorded");

    controller.recordHit(20, kTreble);
    expect(controller.getPlayers()[0].toMap().value("score").toInt() == 441, "valid hit scores");
    expect(controller.getCurrentTurnDarts().size() == 1, "current turn shows the thrown dart");
}

void testBustSignalAndNextPlayer()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startGame({ f.alice, f.bob }, 40, kDoubleOut, 1, 1);

    int bustPlayer = -1;
    QObject::connect(&controller, &GameController::bust, [&](int index) { bustPlayer = index; });

    controller.recordHit(20, kSingle); // 40 -> 20
    controller.recordHit(19, kSingle); // 20 -> 1 -> bust
    expect(bustPlayer == 0, "bust signal names the busting player");
    expect(controller.getPlayers()[0].toMap().value("score").toInt() == 40, "bust reverts the whole turn");
    expect(controller.isTurnComplete() && controller.isTurnBust(), "the bust completes the turn");
    expect(controller.getCurrentPlayerIndex() == 0, "the turn stays with Alice until nextTurn");

    int ignored = 0;
    QObject::connect(&controller, &GameController::hitIgnoredTurnComplete, [&] { ++ignored; });
    controller.recordHit(20, kSingle);
    expect(ignored == 1, "hits after a complete turn are ignored and reported");
    expect(controller.getCurrentTurnDarts().size() == 2, "the ignored hit isn't recorded");

    controller.nextTurn();
    expect(controller.getCurrentPlayerIndex() == 1, "nextTurn passes to Bob");
    expect(!controller.isTurnComplete() && !controller.isTurnBust(), "Bob's turn is open");

    controller.recordHit(5, kSingle);
    controller.nextTurn();
    expect(controller.getCurrentPlayerIndex() == 0, "nextTurn ends Bob's turn early");
    expect(controller.getPlayers()[1].toMap().value("score").toInt() == 35, "remaining darts count as misses");
    controller.undoLastThrow();
    expect(controller.getCurrentPlayerIndex() == 1 && controller.getDartsThrownInTurn() == 2,
           "undo goes back into Bob's turn, removing one filled-in miss");
}

void testBoardTakeout()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startGame({ f.alice, f.bob }, 501, kDoubleOut, 1, 1);

    controller.handleBoardTakeout();
    expect(controller.getCurrentPlayerIndex() == 0, "a takeout before any dart of the turn is ignored");
    expect(!controller.canUndo(), "the ignored takeout records nothing");

    controller.recordHit(20, kTreble);
    controller.recordHit(20, kTreble);
    controller.recordHit(20, kTreble);
    controller.recordHit(5, kSingle); // detected while pulling the darts
    expect(controller.getPlayers()[0].toMap().value("score").toInt() == 321, "hits during the takeout don't count");

    controller.handleBoardTakeout();
    expect(controller.getCurrentPlayerIndex() == 1, "takeout after a complete turn passes to Bob");

    controller.handleBoardTakeout(); // Alice's darts pulled late
    expect(controller.getCurrentPlayerIndex() == 1, "a late takeout doesn't end Bob's untouched turn");

    controller.recordHit(20, kSingle); // Bob: one detected dart, two bounced out
    controller.handleBoardTakeout();
    expect(controller.getCurrentPlayerIndex() == 0, "takeout after a partial turn ends it");
    expect(controller.getPlayers()[1].toMap().value("score").toInt() == 481, "undetected darts count as misses");
}

void testConfirmThenSave()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startGame({ f.alice, f.bob }, 40, kDoubleOut, 1, 1);

    int matchWonPlayer = -1;
    int savedGameId = -1;
    QObject::connect(&controller, &GameController::matchWon, [&](int index) { matchWonPlayer = index; });
    QObject::connect(&controller, &GameController::matchSaved, [&](int id) { savedGameId = id; });

    controller.recordHit(10, kSingle); // 40 -> 30 (attempt: 40 is finishable)
    controller.recordHit(15, kDouble); // 30 -> 0 checkout
    expect(matchWonPlayer == 0, "matchWon fires for Alice");
    expect(controller.isAwaitingConfirmation(), "a won match waits for confirmation");
    expect(f.db.getGameHistory().empty(), "nothing is saved before confirmation");
    expect(controller.canUndo(), "the checkout can still be undone before confirming");

    // The board mis-detected the finishing dart: undo it and enter the
    // real one.
    controller.undoLastThrow();
    expect(controller.getState() == GameController::GameState::InProgress, "undo reopens the match");
    expect(!controller.isAwaitingConfirmation(), "no confirmation pending after undo");
    expect(controller.getLastLegWinnerIndex() == -1, "leg winner is cleared by undoing the checkout");

    controller.recordHit(15, kSingle); // 30 -> 15, Alice's turn continues (2 darts)
    controller.recordHit(3, kSingle);  // 15 -> 12, turn complete
    controller.nextTurn();
    controller.recordHit(20, kDouble); // Bob: 40 -> 0 checkout
    expect(matchWonPlayer == 1, "matchWon fires for Bob");

    expect(controller.confirmMatchResult(), "confirming saves the match");
    expect(savedGameId > 0, "matchSaved carries the new game id");
    expect(!controller.isAwaitingConfirmation(), "confirmation is no longer pending");
    expect(!controller.canUndo(), "undo is disabled once the match is confirmed");
    controller.undoLastThrow();
    expect(controller.getState() == GameController::GameState::MatchFinished, "undo after confirming is a no-op");
    expect(!controller.confirmMatchResult(), "a match can only be confirmed once");

    const auto saved = f.db.getGameDetails(savedGameId);
    expect(saved.has_value(), "saved game can be read back");
    if (!saved) {
        return;
    }
    expect(saved->winnerPlayerId == f.bob, "winner is stored by storage id");
    expect(saved->throws.size() == 4, "the undone dart is not part of the saved log");
    expect(saved->throws[0].isCheckoutAttempt, "a dart from 40 counts as a checkout attempt");
    expect(!saved->throws[2].isCheckoutAttempt, "a dart from 15 (odd) is not a double-out attempt");
    expect(saved->throws[3].isSuccessfulCheckout && saved->throws[3].playerId == f.bob, "last dart is Bob's successful checkout");
    expect(saved->setsWonByPlayer.size() == 2 && saved->setsWonByPlayer[1] == 1, "sets won are stored per player");
}

void testMultiLegLogSurvivesLegReset()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startGame({ f.alice, f.bob }, 40, kDoubleOut, 2, 1);

    controller.recordHit(20, kDouble); // Alice wins leg 1
    expect(controller.getState() == GameController::GameState::LegFinished, "leg finished, not the match");
    expect(!controller.confirmMatchResult(), "a leg win can't be confirmed as a match");

    controller.startNextLeg();
    expect(!controller.canUndo(), "undo doesn't reach back into the previous leg");
    expect(controller.getCurrentPlayerIndex() == 1, "Bob starts leg 2");

    controller.recordHit(20, kDouble); // Bob wins leg 2
    controller.startNextLeg();
    controller.recordHit(20, kDouble); // Alice starts leg 3 and wins the match
    expect(controller.isAwaitingConfirmation(), "match won after leg 3");
    expect(controller.confirmMatchResult(), "match saves");

    const auto history = f.db.getGameHistory();
    expect(history.size() == 1, "one game in history");
    const auto saved = f.db.getGameDetails(history.front().id);
    expect(saved && saved->throws.size() == 3, "throws from every leg are saved, not just the last one");
    if (saved && saved->throws.size() == 3) {
        expect(saved->throws[0].legNumber == 1 && saved->throws[1].legNumber == 2 && saved->throws[2].legNumber == 3,
               "each throw keeps its leg number");
    }
}

void testAbandonDiscards()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startGame({ f.alice }, 40, kDoubleOut, 1, 1);
    controller.recordHit(20, kDouble);
    controller.abandonGame();
    expect(controller.getState() == GameController::GameState::NotStarted, "abandon resets to NotStarted");
    expect(controller.getPlayers().isEmpty(), "abandon clears the players");
    expect(f.db.getGameHistory().empty(), "abandoned matches are never saved");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testStartGameValidation();
    testInvalidAndIgnoredHits();
    testBustSignalAndNextPlayer();
    testBoardTakeout();
    testConfirmThenSave();
    testMultiLegLogSurvivesLegReset();
    testAbandonDiscards();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}
