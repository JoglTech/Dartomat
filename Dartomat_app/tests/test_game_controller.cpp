// Unit tests for app/controllers/GameController: hit validation, the
// match-wide throw log and checkout flags, and the confirm-then-save flow.
// Plain executable, registered with CTest -- no external test framework.
// Uses an in-memory Database; needs a QCoreApplication for Qt's SQLite
// plugin.

#include <QCoreApplication>
#include <QStringList>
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

constexpr int kMiss = static_cast<int>(GameController::Ring::Miss);
constexpr int kOuterBull = static_cast<int>(GameController::Ring::OuterBull);
constexpr int kInnerBull = static_cast<int>(GameController::Ring::InnerBull);

int typeOf(GameController::GameType type)
{
    return static_cast<int>(type);
}

void testStartMatchValidation()
{
    Fixture f;
    GameController controller(&f.db);

    expect(!controller.startMatch({ f.alice }, 99, {}), "an unknown game type is rejected");
    expect(!controller.startMatch({ f.alice }, typeOf(GameController::GameType::Killer), {}),
           "Killer with one player is rejected");
    expect(!controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::Killer), { { "lives", 0 } }),
           "zero lives are rejected");
    expect(!controller.startMatch({ f.alice }, typeOf(GameController::GameType::X01), { { "checkInRule", 3 } }),
           "an unknown check-in rule is rejected");
    expect(!controller.startMatch({ f.alice }, typeOf(GameController::GameType::Cricket), { { "cricketMode", "x" } }),
           "a non-number option is rejected");
    expect(controller.getState() == GameController::GameState::NotStarted, "rejected starts change nothing");

    expect(controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::Killer), { { "lives", 5 } }),
           "Killer with two players starts");
    expect(controller.getGameType() == GameController::GameType::Killer && controller.getGameName() == "Killer",
           "game type and name are exposed");
    const QVariantMap options = controller.getGameOptions();
    expect(options.value("lives").toInt() == 5 && options.value("legsToWinSet").toInt() == 1,
           "the options come back, with one leg by default");
    expect(controller.getPlayers()[0].toMap().value("scoreText").toString() == QString::fromUtf8("\u2665 5"),
           "Killer shows the lives");
    expect(controller.getPlayers()[0].toMap().value("detail").toString().startsWith("Number "),
           "Killer shows the number");

    expect(controller.startMatch({ f.alice }, typeOf(GameController::GameType::X01),
                                 { { "startingScore", 170 }, { "checkInRule", 1 } }),
           "X01 with double in starts");
    expect(controller.getGameName() == "170" && controller.getCheckInRule() == GameController::CheckInRule::DoubleIn,
           "X01 is named after its starting score");
    expect(controller.getTargetText() == "Double in", "the target tells to double in");
    expect(controller.getPlayers()[0].toMap().value("detail").toString() == "Not in yet", "not in yet");
}

void testCricketThroughController()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::Cricket), {});
    expect(controller.getCricketMarks().size() == 2, "one marks row per player");

    controller.recordHit(20, kTreble);
    controller.recordHit(20, kDouble);
    QVariantMap alice = controller.getCricketMarks()[0].toMap();
    expect(alice.value("marks").toList()[5].toInt() == 3 && alice.value("points").toInt() == 40,
           "marks and points per player");
    controller.recordHit(25, kOuterBull);
    alice = controller.getCricketMarks()[0].toMap();
    expect(alice.value("marks").toList()[6].toInt() == 1, "the outer bull is one bull mark");
    controller.nextTurn();
    controller.recordHit(20, kTreble);
    expect(controller.getCricketDeadTargets()[5].toBool(), "the 20 is dead once both closed it");

    controller.startGame({ f.alice }, 501, kDoubleOut, 1, 1);
    expect(controller.getCricketMarks().isEmpty(), "no marks outside cricket");
}

void testRoundGameEndsOnNextTurnAndSaves()
{
    Fixture f;
    GameController controller(&f.db);
    int drawn = 0;
    int matchWonBy = -1;
    QObject::connect(&controller, &GameController::legDrawn, [&] { ++drawn; });
    QObject::connect(&controller, &GameController::matchWon, [&](int index) { matchWonBy = index; });

    controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::Highscore), { { "rounds", 1 } });
    expect(controller.getRoundLimit() == 1 && controller.getRound() == 1, "round 1 of 1");
    controller.recordHit(20, kSingle);
    controller.nextTurn();
    controller.recordHit(20, kSingle);
    controller.nextTurn(); // fills Bob's turn with misses: the last one ends the leg
    expect(controller.getState() == GameController::GameState::LegFinished && controller.isLastLegDrawn(),
           "20 against 20 is a drawn leg");
    expect(drawn == 1, "legDrawn is emitted");
    expect(controller.getLastLegWinnerIndex() == -1, "a draw has no winner");

    controller.startNextLeg();
    expect(controller.getCurrentPlayerIndex() == 1, "Bob starts the replayed leg");
    controller.recordHit(20, kTreble); // Bob 60
    controller.nextTurn();
    controller.recordHit(1, kSingle); // Alice 1 -- Bob wins although Alice threw last
    controller.nextTurn();
    expect(matchWonBy == 1 && controller.isAwaitingConfirmation(), "the match is won by Bob, not the thrower");

    expect(controller.confirmMatchResult(), "the match is saved");
    const auto history = f.db.getGameHistory();
    expect(history.size() == 1 && history[0].config.type == core::GameType::Highscore && history[0].config.rounds == 1,
           "the saved game keeps its type and options");
    expect(history.size() == 1 && history[0].winnerPlayerId == f.bob, "Bob is saved as the winner");
    const auto details = f.db.getGameDetails(history[0].id);
    expect(details && details->throws.size() == 12, "all 12 darts (with the filled-in misses) are logged");
    expect(f.db.getPlayerStatistics(f.bob).totalThrows == 0, "non-X01 darts don't count for the X01 average");
}

void testTurnNoteAndRematch()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::Splitscore), {});
    expect(controller.getTargetText() == "15", "Splitscore starts on the 15");
    controller.recordHit(0, kMiss);
    controller.recordHit(0, kMiss);
    controller.recordHit(0, kMiss);
    expect(controller.getTurnNote() == "HALVED", "the turn note shows the halving");
    expect(controller.getPlayers()[0].toMap().value("score").toInt() == 20, "40 halved to 20");
    controller.undoLastThrow();
    expect(controller.getPlayers()[0].toMap().value("score").toInt() == 40 && controller.getTurnNote().isEmpty(),
           "undo takes the halving back");

    controller.startMatch({ f.bob, f.alice }, typeOf(GameController::GameType::AroundTheClock),
                          { { "aroundTheClockMode", 2 }, { "aroundTheClockBull", false }, { "legsToWinSet", 2 } });
    controller.recordHit(1, kSingle);
    expect(controller.rematch(), "rematch starts the same game again");
    const QVariantMap options = controller.getGameOptions();
    expect(controller.getGameType() == GameController::GameType::AroundTheClock
               && options.value("aroundTheClockMode").toInt() == 2 && !options.value("aroundTheClockBull").toBool()
               && options.value("legsToWinSet").toInt() == 2,
           "rematch keeps the game and its options");
    expect(controller.getPlayers()[0].toMap().value("name").toString() == "Bob", "rematch keeps the order");
    expect(controller.getPlayers()[0].toMap().value("scoreText").toString() == "1", "and starts over");
}

void testShanghaiWinThroughController()
{
    Fixture f;
    const int carol = f.db.addPlayer("Carol");
    GameController controller(&f.db);
    controller.startMatch({ f.alice, f.bob, carol }, typeOf(GameController::GameType::Shanghai), {});
    controller.recordHit(1, kSingle);
    controller.recordHit(1, kDouble);
    controller.recordHit(1, kTreble);
    expect(controller.getState() == GameController::GameState::MatchFinished, "a Shanghai ends the match");
    expect(controller.getTurnNote() == "SHANGHAI!", "and says so");
    expect(controller.getLastLegWinnerIndex() == 0, "Alice wins");
    controller.recordHit(25, kInnerBull);
    expect(controller.getCurrentTurnDarts().size() == 3, "no darts after the match is over");
}

void testBullOffThroughController()
{
    Fixture f;
    const int carol = f.db.addPlayer("Carol");
    GameController controller(&f.db);
    QStringList decided;
    QObject::connect(&controller, &GameController::bullOffDecided, [&](const QString &name) { decided << name; });
    QVariantList started;
    QObject::connect(&controller, &GameController::gameStarted, [&](const QVariantList &ids) { started = ids; });

    expect(controller.startBullOff({ f.alice, f.bob, carol }, typeOf(GameController::GameType::X01), {}),
           "a bull-off starts");
    expect(controller.isBullOffActive() && controller.getBullOffPlayers().size() == 3, "it lists the line-up");
    expect(started == QVariantList({ f.alice, f.bob, carol }), "the line-up as chosen is remembered");

    controller.handleBoardTakeout();
    controller.nextTurn();
    expect(controller.isBullOffActive() && controller.getBullOffPlayers()[0].toMap().value("throwing").toBool(),
           "takeouts and Next don't disturb it");

    controller.recordHit(20, kSingle, 90.0); // Alice
    controller.recordHit(25, kOuterBull, 12.0); // Bob
    expect(controller.canUndo(), "a bull-off dart can be undone");
    controller.undoLastThrow();
    expect(controller.getBullOffPlayers()[1].toMap().value("throwing").toBool(), "Bob again after undo");
    controller.recordHit(25, kOuterBull, 12.0);
    controller.recordHit(3, kSingle, 70.0); // Carol
    expect(!controller.isBullOffActive() && decided == QStringList({ "Bob" }), "Bob is closest");

    const QVariantList players = controller.getPlayers();
    expect(players[0].toMap().value("name").toString() == "Bob" && players[1].toMap().value("name").toString() == "Carol"
               && players[2].toMap().value("name").toString() == "Alice",
           "Bob starts, then round the table");
    expect(controller.getCurrentTurnDarts().isEmpty() && controller.getState() == GameController::GameState::InProgress,
           "the match starts fresh");

    controller.recordHit(20, kTreble);
    expect(controller.rematch() && controller.isBullOffActive(), "a rematch bulls off again");
    expect(controller.getBullOffPlayers()[0].toMap().value("name").toString() == "Alice", "from the chosen line-up");
    controller.decideBullOff(2);
    expect(!controller.isBullOffActive() && controller.getPlayers()[0].toMap().value("name").toString() == "Carol",
           "decided by hand");

    expect(controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::X01), {})
               && !controller.isBullOffActive(),
           "a normal start has no bull-off");
    expect(controller.rematch() && !controller.isBullOffActive(), "nor does its rematch");
}

void testAveragesThroughController()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::X01), {});
    controller.recordHit(20, kTreble);
    const QVariantMap alice = controller.getPlayers()[0].toMap();
    expect(alice.value("legAverage").toDouble() > 179.9 && alice.value("matchAverage").toDouble() > 179.9,
           "X01 shows live averages");
    controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::Cricket), {});
    expect(controller.getPlayers()[0].toMap().value("legAverage").toDouble() < 0, "other games don't");
}

void testCorrectDart()
{
    Fixture f;
    GameController controller(&f.db);
    controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::X01), { { "startingScore", 101 } });
    controller.recordHit(20, kTreble); // 41
    controller.recordHit(1, kSingle);  // 40
    controller.recordHit(5, kSingle);  // 35
    expect(controller.correctDart(1, 20, kSingle), "the middle dart can be corrected");
    QVariantList darts = controller.getCurrentTurnDarts();
    expect(darts.size() == 3 && darts[0].toMap().value("sector").toInt() == 20
               && darts[1].toMap().value("sector").toInt() == 20 && darts[1].toMap().value("ring").toInt() == kSingle
               && darts[2].toMap().value("sector").toInt() == 5,
           "only that dart changes");
    expect(controller.getPlayers()[0].toMap().value("score").toInt() == 16, "and the score follows: 101-60-20-5");

    // A correction that busts: the darts after it are dropped.
    expect(controller.correctDart(0, 20, kTreble) && controller.correctDart(1, 20, kTreble), "a bust by correction");
    expect(controller.isTurnBust() && controller.getCurrentTurnDarts().size() == 2
               && controller.getPlayers()[0].toMap().value("score").toInt() == 101,
           "busts the turn; the third dart is gone");

    expect(!controller.correctDart(2, 20, kSingle), "no third dart to correct");
    expect(!controller.correctDart(0, 25, kTreble), "an impossible field is refused");

    controller.nextTurn();
    expect(!controller.correctDart(0, 1, kSingle), "nothing to correct at the start of a turn");
}

void testBoardAccuracyFromController()
{
    Fixture f;
    GameController controller(&f.db);
    controller.setBoardConnected(true);
    controller.startMatch({ f.alice }, typeOf(GameController::GameType::Highscore), { { "rounds", 1 } });
    controller.recordBoardHit(20, kTreble);
    controller.recordBoardHit(19, kSingle);
    controller.correctDart(1, 19, kTreble); // the board got it wrong
    controller.recordHit(0, kMiss);        // a bounce-out: not the board's fault
    expect(controller.getState() == GameController::GameState::MatchFinished, "the one round is over");
    expect(controller.confirmMatchResult(), "saved");
    storage::Database::BoardAccuracy accuracy = f.db.getBoardAccuracy();
    expect(accuracy.detected == 1 && accuracy.corrected == 1, "one detected right, one corrected");

    controller.startMatch({ f.alice }, typeOf(GameController::GameType::Highscore), { { "rounds", 1 } });
    controller.recordHit(20, kSingle); // the board missed it
    controller.setBoardConnected(false);
    controller.recordHit(20, kSingle); // no board: doesn't count
    controller.recordBoardHit(20, kSingle); // e.g. the simulator
    controller.confirmMatchResult();
    accuracy = f.db.getBoardAccuracy();
    expect(accuracy.detected == 1 && accuracy.corrected == 2, "entered by hand while connected counts as missed");
}

void testUncertainDart()
{
    Fixture f;
    GameController controller(&f.db);
    controller.setBoardConnected(true);
    controller.startMatch({ f.alice, f.bob }, typeOf(GameController::GameType::X01), { { "startingScore", 501 } });
    const auto uncertain = [&controller](int index) {
        const QVariantList darts = controller.getCurrentTurnDarts();
        return index < darts.size() && darts[index].toMap().value("uncertain").toBool();
    };
    controller.recordBoardHit(20, kTreble);
    controller.markLastBoardDartUncertain();
    expect(uncertain(0), "the board's doubt is marked on its dart");
    controller.recordBoardHit(1, kSingle);
    expect(uncertain(0) && !uncertain(1), "only on that one");
    controller.recordBoardHit(5, kSingle);
    controller.markLastBoardDartUncertain();
    expect(controller.correctDart(1, 20, kSingle) && uncertain(0) && !uncertain(1) && uncertain(2),
           "correcting another dart keeps the marks");
    expect(controller.correctDart(0, 20, kTreble) == true && uncertain(2), "nothing to change: kept");
    expect(controller.correctDart(2, 1, kSingle) && !uncertain(2), "correcting the dart clears it");
    controller.nextTurn();
    controller.recordHit(20, kSingle);
    controller.markLastBoardDartUncertain();
    expect(!uncertain(0), "a dart entered by hand isn't the board's");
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
    testStartMatchValidation();
    testCricketThroughController();
    testRoundGameEndsOnNextTurnAndSaves();
    testTurnNoteAndRematch();
    testShanghaiWinThroughController();
    testBullOffThroughController();
    testAveragesThroughController();
    testCorrectDart();
    testBoardAccuracyFromController();
    testUncertainDart();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}
