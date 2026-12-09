// Unit tests for core/game (Dart, Player, GameEngine). Plain executable,
// registered with CTest -- no external test framework.

#include <iostream>
#include <string>

#include "core/game/Dart.h"
#include "core/game/GameEngine.h"
#include "core/game/GameState.h"
#include "core/game/Player.h"

using namespace dartomat::core;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

GameConfig singleLegConfig(int startingScore)
{
    GameConfig config;
    config.startingScore = startingScore;
    config.checkoutRule = CheckoutRule::DoubleOut;
    config.legsToWinSet = 1;
    config.setsToWinMatch = 1;
    return config;
}

void testDartPointsAndDouble()
{
    expect(Dart().getPoints() == 0, "default-constructed dart is a miss");

    expect(Dart(20, Ring::Single).getPoints() == 20, "single 20 scores 20");
    expect(Dart(20, Ring::Double).getPoints() == 40, "double 20 scores 40");
    expect(Dart(20, Ring::Treble).getPoints() == 60, "treble 20 scores 60");
    expect(Dart(0, Ring::OuterBull).getPoints() == 25, "outer bull scores 25");
    expect(Dart(0, Ring::InnerBull).getPoints() == 50, "inner bull scores 50");
    expect(Dart(0, Ring::Miss).getPoints() == 0, "miss scores 0");

    expect(Dart(20, Ring::Double).isDouble(), "a double segment counts as a double");
    expect(Dart(0, Ring::InnerBull).isDouble(), "inner bull counts as a double");
    expect(!Dart(20, Ring::Single).isDouble(), "a single segment is not a double");
    expect(!Dart(20, Ring::Treble).isDouble(), "a treble segment is not a double");
}

void testNormalScoring()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(501));

    engine.recordThrow(Dart(20, Ring::Treble)); // 60
    expect(engine.getPlayers()[0].getScore() == 441, "score decreases by throw value");
    expect(engine.getCurrentPlayerIndex() == 0, "still Alice's turn after 1 dart");

    engine.recordThrow(Dart(20, Ring::Treble)); // 60
    engine.recordThrow(Dart(20, Ring::Treble)); // 60
    expect(engine.getPlayers()[0].getScore() == 321, "score after 3 darts (180 total)");
    expect(engine.isTurnComplete(), "the turn is complete after 3 darts");
    expect(engine.getCurrentPlayerIndex() == 0, "the turn does not pass on its own");
    expect(engine.recordThrow(Dart(20, Ring::Single)) == ThrowOutcome::Ignored, "a 4th dart is ignored");
    expect(engine.getPlayers()[0].getScore() == 321, "the ignored dart doesn't score");

    expect(engine.endTurn(), "endTurn passes the turn");
    expect(engine.getCurrentPlayerIndex() == 1, "turn passes to Bob after endTurn");
    expect(engine.getDartsThrownInCurrentTurn() == 0, "dart count resets for the new turn");
    expect(!engine.isTurnComplete(), "Bob's turn is open");
}

void testBustOverScore()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(40));

    engine.recordThrow(Dart(20, Ring::Treble)); // 60 > 40 -> bust
    expect(engine.getPlayers()[0].getScore() == 40, "score is unchanged after a bust");
    expect(engine.isTurnComplete() && engine.isTurnBust(), "a bust completes the turn and is flagged");
    engine.endTurn();
    expect(engine.getCurrentPlayerIndex() == 1, "turn passes to the next player after a bust");
    expect(!engine.isTurnBust(), "the bust flag is cleared for the next turn");
}

void testBustOnOneUnderDoubleOut()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(4));

    engine.recordThrow(Dart(3, Ring::Single)); // 4 - 3 = 1 -> bust (double-out)
    expect(engine.getPlayers()[0].getScore() == 4, "leaving exactly 1 under double-out is a bust");
    expect(engine.isTurnComplete(), "bust-on-one completes the turn");
}

void testCheckoutRequiresDoubleUnderDoubleOut()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(20));

    engine.recordThrow(Dart(20, Ring::Single)); // reaches 0, not a double -> bust
    expect(engine.getPlayers()[0].getScore() == 20, "reaching 0 without a double busts under double-out");
    expect(engine.getState() == GameState::InProgress, "game continues after a failed double-out checkout");
    expect(engine.isTurnBust(), "the failed checkout is a bust");
}

void testStraightOutCheckout()
{
    GameConfig config = singleLegConfig(20);
    config.checkoutRule = CheckoutRule::StraightOut;

    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, config);

    engine.recordThrow(Dart(20, Ring::Single)); // reaches 0, straight out -> checkout
    expect(engine.getState() == GameState::MatchFinished, "single-leg straight-out match finishes on checkout");
}

void testMasterOutCheckout()
{
    GameConfig config = singleLegConfig(60);
    config.checkoutRule = CheckoutRule::MasterOut;

    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, config);

    engine.recordThrow(Dart(20, Ring::Treble)); // reaches 0 via a treble -> valid master-out checkout
    expect(engine.getState() == GameState::MatchFinished, "a treble finish counts as valid under master-out");
}

void testSoloGame()
{
    GameEngine engine;
    engine.startGame({"Solo"}, singleLegConfig(2));

    expect(engine.getPlayers().size() == 1, "solo game has exactly one player");

    engine.recordThrow(Dart(1, Ring::Double)); // 2 - 2 = 0, valid double
    expect(engine.getState() == GameState::MatchFinished, "a solo player can check out and finish the match");
}

void testEmptyPlayerListIsNoOp()
{
    GameEngine engine;
    engine.startGame({}, singleLegConfig(501));

    expect(engine.getState() == GameState::NotStarted, "starting with no players leaves the state NotStarted");
    expect(engine.getPlayers().empty(), "starting with no players creates no players");
}

void testLegProgressionAndStarterAlternates()
{
    GameConfig config;
    config.startingScore = 2;
    config.checkoutRule = CheckoutRule::StraightOut;
    config.legsToWinSet = 2;
    config.setsToWinMatch = 1;

    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, config);

    // Leg 1: Alice starts (first player in the list) and checks out.
    expect(engine.getCurrentPlayerIndex() == 0, "Alice starts the first leg");
    engine.recordThrow(Dart(2, Ring::Single));
    expect(engine.getLegsWon(0) == 1, "Alice is credited with leg 1");
    expect(engine.getState() == GameState::LegFinished, "the set continues -- Alice only has 1 of 2 legs needed");

    // Leg 2: the starter alternates to Bob, who also checks out.
    engine.startNextLeg();
    expect(engine.getCurrentPlayerIndex() == 1, "the leg starter alternates to Bob for leg 2");
    engine.recordThrow(Dart(2, Ring::Single));
    expect(engine.getLegsWon(1) == 1, "Bob is credited with leg 2");
    expect(engine.getState() == GameState::LegFinished, "the set still continues -- 1 leg each");

    // Leg 3: the starter alternates back to Alice, who wins the decider.
    engine.startNextLeg();
    expect(engine.getCurrentPlayerIndex() == 0, "the leg starter alternates back to Alice for leg 3");
    engine.recordThrow(Dart(2, Ring::Single));
    expect(engine.getLegsWon(0) == 2, "Alice reaches legsToWinSet");
    expect(engine.getState() == GameState::MatchFinished, "winning the set also wins the single-set match");
}

void testSetProgressionResetsLegCounts()
{
    GameConfig config;
    config.startingScore = 2;
    config.checkoutRule = CheckoutRule::StraightOut;
    config.legsToWinSet = 1;
    config.setsToWinMatch = 2;

    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, config);

    engine.recordThrow(Dart(2, Ring::Single)); // Alice wins leg 1 -> set 1
    expect(engine.getSetsWon(0) == 1, "Alice wins set 1");
    expect(engine.getState() == GameState::SetFinished, "the match continues -- 1 of 2 sets needed");

    engine.startNextLeg(); // starts set 2
    expect(engine.getCurrentSetNumber() == 2, "the set number advances");
    expect(engine.getLegsWon(0) == 0, "the leg count resets for the new set");
    expect(engine.getLegsWon(1) == 0, "the leg count resets for the new set");
    expect(engine.getCurrentPlayerIndex() == 1, "the leg starter still alternates across the set boundary");

    engine.recordThrow(Dart(2, Ring::Single)); // Bob wins leg 1 -> set 2
    expect(engine.getSetsWon(1) == 1, "Bob wins set 2");
    expect(engine.getState() == GameState::SetFinished, "the match continues -- 1 set each");

    engine.startNextLeg(); // starts set 3, the decider
    expect(engine.getCurrentSetNumber() == 3, "the set number advances again");
    expect(engine.getCurrentPlayerIndex() == 0, "the leg starter alternates back to Alice");

    engine.recordThrow(Dart(2, Ring::Single)); // Alice wins the deciding set
    expect(engine.getSetsWon(0) == 2, "Alice reaches setsToWinMatch");
    expect(engine.getState() == GameState::MatchFinished, "the match finishes once a player reaches setsToWinMatch");
}

void testUndoRestoresScoreAndTurn()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(501));

    engine.recordThrow(Dart(20, Ring::Treble)); // 501 -> 441
    engine.undoLastThrow();

    expect(engine.getPlayers()[0].getScore() == 501, "undo restores the score");
    expect(engine.getCurrentPlayerIndex() == 0, "undo restores the current player");
    expect(engine.getDartsThrownInCurrentTurn() == 0, "undo restores the dart count");
    expect(engine.getPlayers()[0].getCurrentLegThrows().empty(), "undo removes the recorded dart from history");
}

void testUndoAcrossTurnBoundary()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(501));

    engine.recordThrow(Dart(1, Ring::Single));
    engine.recordThrow(Dart(1, Ring::Single));
    engine.recordThrow(Dart(1, Ring::Single)); // 3rd dart -> turn complete
    engine.endTurn();
    expect(engine.getCurrentPlayerIndex() == 1, "turn passed to Bob");

    engine.undoLastThrow(); // undo Alice's 3rd dart
    expect(engine.getCurrentPlayerIndex() == 0, "undo restores the turn to Alice");
    expect(!engine.isTurnComplete(), "Alice's turn is open again after undoing her 3rd dart");
    expect(engine.getDartsThrownInCurrentTurn() == 2, "undo restores the dart count mid-turn");
    expect(engine.getPlayers()[0].getScore() == 499, "score reflects the first two darts only");
}

void testUndoRevertsCheckout()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(20));

    engine.recordThrow(Dart(10, Ring::Double)); // 20 - 20 = 0, valid double -> checkout
    expect(engine.getState() == GameState::MatchFinished, "match finishes on checkout");

    engine.undoLastThrow();
    expect(engine.getState() == GameState::InProgress, "undo reverts the match-finished state");
    expect(engine.getPlayers()[0].getScore() == 20, "undo restores the pre-checkout score");
    expect(engine.getLegsWon(0) == 0, "undo reverts the leg-won credit");
}

void testUndoWithNothingToUndoIsNoOp()
{
    GameEngine engine;
    engine.undoLastThrow(); // no game started -- must not crash
    expect(engine.getState() == GameState::NotStarted, "undo before any game/throw does nothing");
}

void testBustMidTurnRevertsWholeTurn()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(40));

    engine.recordThrow(Dart(20, Ring::Single)); // 40 -> 20
    engine.recordThrow(Dart(19, Ring::Single)); // 20 -> 1 -> bust under double-out
    expect(engine.getPlayers()[0].getScore() == 40, "a bust voids the whole turn, not just the busting dart");
    engine.endTurn();
    expect(engine.getCurrentPlayerIndex() == 1, "turn passes after a mid-turn bust");

    engine.undoLastThrow();
    expect(engine.getPlayers()[0].getScore() == 20, "undoing the busting dart restores the mid-turn score");
    expect(engine.getCurrentPlayerIndex() == 0, "undoing the bust gives the turn back");
    expect(!engine.isTurnComplete() && !engine.isTurnBust(), "undoing the bust reopens the turn");

    engine.recordThrow(Dart(19, Ring::Single)); // bust again
    expect(engine.getPlayers()[0].getScore() == 40, "bust after undo still reverts to the turn's start score");
}

void testBustUsesCurrentTurnStartScore()
{
    GameEngine engine;
    engine.startGame({"Alice"}, singleLegConfig(100));

    engine.recordThrow(Dart(20, Ring::Single));
    engine.recordThrow(Dart(20, Ring::Single));
    engine.recordThrow(Dart(20, Ring::Single)); // 100 -> 40, turn complete
    engine.endTurn();                           // solo: Alice again
    engine.recordThrow(Dart(20, Ring::Single)); // 40 -> 20
    engine.recordThrow(Dart(20, Ring::Treble)); // 20 - 60 < 0 -> bust
    expect(engine.getPlayers()[0].getScore() == 40, "bust reverts to the start of the *current* turn, not the leg");
}

void testRecordThrowOutcome()
{
    GameEngine engine;
    expect(engine.recordThrow(Dart(20, Ring::Single)) == ThrowOutcome::Ignored, "throws before a game starts are ignored");

    engine.startGame({"Alice", "Bob"}, singleLegConfig(40));
    expect(engine.recordThrow(Dart(10, Ring::Single)) == ThrowOutcome::Scored, "normal throw reports Scored");
    expect(engine.recordThrow(Dart(20, Ring::Treble)) == ThrowOutcome::Bust, "overshooting reports Bust");
    engine.endTurn();
    expect(engine.recordThrow(Dart(20, Ring::Double)) == ThrowOutcome::Checkout, "Bob's D20 from 40 reports Checkout");
    expect(engine.recordThrow(Dart(20, Ring::Single)) == ThrowOutcome::Ignored, "throws after the match ended are ignored");
}

void testCanUndo()
{
    GameEngine engine;
    engine.startGame({"Alice", "Bob"}, singleLegConfig(501));
    expect(!engine.canUndo(), "nothing to undo at the start of a game");
    engine.recordThrow(Dart(20, Ring::Single));
    expect(engine.canUndo(), "a recorded throw can be undone");
    engine.undoLastThrow();
    expect(!engine.canUndo(), "undo stack is empty again after undoing the only throw");
}

void testEndTurnEarly()
{
    GameEngine engine;
    expect(!engine.endTurn(), "endTurn without a game does nothing");

    engine.startGame({"Alice", "Bob"}, singleLegConfig(501));
    engine.recordThrow(Dart(20, Ring::Single));
    expect(engine.endTurn(), "a turn can be ended before 3 darts");
    expect(engine.getCurrentPlayerIndex() == 1, "Bob is up after ending Alice's turn early");
    expect(engine.getPlayers()[0].getScore() == 481, "Alice keeps the darts she threw");

    engine.recordThrow(Dart(10, Ring::Double)); // Bob 501 -> 481
    engine.recordThrow(Dart(20, Ring::Double)); // 481 -> 441
    engine.recordThrow(Dart(5, Ring::Single));  // 441 -> 436
    engine.endTurn();
    engine.recordThrow(Dart(20, Ring::Single));
    expect(engine.getCurrentPlayerIndex() == 0 && engine.getPlayers()[0].getScore() == 461, "rotation wraps back to Alice");
}

void testCanFinishWithOneDart()
{
    expect(GameEngine::canFinishWithOneDart(40, CheckoutRule::DoubleOut), "40 is a D20 finish");
    expect(GameEngine::canFinishWithOneDart(50, CheckoutRule::DoubleOut), "50 is a bull finish under double-out");
    expect(!GameEngine::canFinishWithOneDart(41, CheckoutRule::DoubleOut), "odd scores can't be finished with one double");
    expect(!GameEngine::canFinishWithOneDart(42, CheckoutRule::DoubleOut), "42 is above the highest double");
    expect(!GameEngine::canFinishWithOneDart(60, CheckoutRule::DoubleOut), "T20 doesn't finish under double-out");
    expect(GameEngine::canFinishWithOneDart(60, CheckoutRule::MasterOut), "T20 finishes under master-out");
    expect(!GameEngine::canFinishWithOneDart(25, CheckoutRule::MasterOut), "outer bull isn't a master-out finish");
    expect(GameEngine::canFinishWithOneDart(25, CheckoutRule::StraightOut), "outer bull finishes straight-out");
    expect(GameEngine::canFinishWithOneDart(17, CheckoutRule::StraightOut), "any single finishes straight-out");
    expect(!GameEngine::canFinishWithOneDart(59, CheckoutRule::StraightOut), "59 isn't any single dart's value");
    expect(!GameEngine::canFinishWithOneDart(0, CheckoutRule::StraightOut), "0 is not a finish");
}

} // namespace

int main()
{
    testDartPointsAndDouble();
    testNormalScoring();
    testBustOverScore();
    testBustOnOneUnderDoubleOut();
    testCheckoutRequiresDoubleUnderDoubleOut();
    testStraightOutCheckout();
    testMasterOutCheckout();
    testSoloGame();
    testEmptyPlayerListIsNoOp();
    testLegProgressionAndStarterAlternates();
    testSetProgressionResetsLegCounts();
    testUndoRestoresScoreAndTurn();
    testUndoAcrossTurnBoundary();
    testUndoRevertsCheckout();
    testUndoWithNothingToUndoIsNoOp();
    testBustMidTurnRevertsWholeTurn();
    testBustUsesCurrentTurnStartScore();
    testRecordThrowOutcome();
    testCanUndo();
    testCanFinishWithOneDart();
    testEndTurnEarly();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}