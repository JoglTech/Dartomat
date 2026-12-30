// Unit tests for the rules of every game (core/game/Games.h) and for what
// the shared Game base does for all of them: turns, rounds, legs, draws and
// undo. Plain executable, registered with CTest.

#include <initializer_list>
#include <iostream>
#include <string>

#include "core/game/BullOff.h"
#include "core/game/Games.h"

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

GameConfig configFor(GameType type)
{
    GameConfig config;
    config.type = type;
    config.legsToWinSet = 1;
    config.setsToWinMatch = 1;
    return config;
}

Dart s(int sector)
{
    return Dart(sector, Ring::Single);
}

Dart d(int sector)
{
    return Dart(sector, Ring::Double);
}

Dart t(int sector)
{
    return Dart(sector, Ring::Treble);
}

const Dart kMiss(0, Ring::Miss);
const Dart kOuterBull(0, Ring::OuterBull);
const Dart kInnerBull(0, Ring::InnerBull);

// Throws the darts, then passes the turn on (if the leg is still running).
void turn(Game &game, std::initializer_list<Dart> darts)
{
    for (const Dart &dart : darts) {
        game.recordThrow(dart);
    }
    game.endTurn();
}

int score(const Game &game, int player)
{
    return game.getPlayers()[player].getScore();
}

// --- X01 -------------------------------------------------------------------

void testX01DoubleIn()
{
    X01Game game;
    GameConfig config = configFor(GameType::X01);
    config.startingScore = 301;
    config.checkInRule = CheckInRule::DoubleIn;
    game.startGame({ "Alice", "Bob" }, config);

    expect(game.getPlayerDetail(0) == "Not in yet", "double in: nobody is in at the start");
    expect(game.getTargetText() == "Double in", "double in: the target says so");
    game.recordThrow(t(20));
    expect(score(game, 0) == 301, "double in: a treble before the opening double doesn't count");
    game.recordThrow(d(10));
    expect(score(game, 0) == 281, "double in: the opening double counts");
    expect(game.isCheckedIn(0), "double in: Alice is in after D10");
    game.recordThrow(s(20));
    expect(score(game, 0) == 261, "double in: darts after the opening count");
    game.endTurn();

    game.recordThrow(kInnerBull);
    expect(score(game, 1) == 251, "double in: the bullseye opens too");
}

bool near(double value, double expected)
{
    return value > expected - 0.01 && value < expected + 0.01;
}

void testX01Averages()
{
    X01Game game;
    GameConfig config = configFor(GameType::X01);
    config.startingScore = 101;
    config.legsToWinSet = 2;
    game.startGame({ "Alice", "Bob" }, config);
    expect(near(game.getLegAverage(0), 0) && near(game.getMatchAverage(0), 0), "averages: 0 before the first dart");

    game.recordThrow(t(20)); // 41 left
    expect(near(game.getLegAverage(0), 180) && near(game.getMatchAverage(0), 180), "averages: live after one dart");
    game.recordThrow(s(1));
    game.undoLastThrow();
    expect(near(game.getLegAverage(0), 180), "averages: undo takes the dart back");
    game.recordThrow(s(1)); // 40 left
    game.recordThrow(d(20)); // checkout: 101 in 3 darts
    expect(near(game.getLegAverage(0), 101) && near(game.getMatchAverage(0), 101), "averages: 101 in 3 darts");
    expect(near(game.getLegAverage(1), 0), "averages: Bob hasn't thrown");

    game.startNextLeg(); // Bob starts
    expect(near(game.getLegAverage(0), 0) && near(game.getMatchAverage(0), 101), "averages: a new leg starts at 0");
    turn(game, { kMiss, kMiss, kMiss });
    game.recordThrow(t(20)); // 41 left
    game.recordThrow(t(20)); // bust: the turn counts 0
    expect(game.isTurnBust(), "averages: Alice busts");
    expect(near(game.getLegAverage(0), 0), "averages: a bust scores nothing, its darts count");
    expect(near(game.getMatchAverage(0), 101.0 * 3 / 5), "averages: match over both legs");
}

void testBullOff()
{
    BullOff bullOff;
    bullOff.start(3);
    expect(bullOff.isRunning() && bullOff.getThrower() == 0, "bull-off: the first in the line-up throws first");
    bullOff.record(s(20), 80.0);
    bullOff.record(kOuterBull, 10.0);
    expect(bullOff.getThrower() == 2, "bull-off: in line-up order");
    bullOff.record(s(3), 60.0);
    expect(bullOff.isDecided() && bullOff.getWinner() == 1, "bull-off: the outer bull is closest");
    expect(bullOff.getOrder() == std::vector<int>({ 1, 2, 0 }), "bull-off: the winner starts, then round the table");

    BullOff close;
    close.start(2);
    close.record(s(20), 40.0);
    close.record(s(1), 35.0);
    expect(close.getWinner() == 1, "bull-off: outside the bull, the distance decides");

    BullOff tie;
    tie.start(3);
    tie.record(kInnerBull);
    tie.record(s(5), 30.0);
    tie.record(kInnerBull);
    expect(tie.isRunning() && tie.getRound() == 2, "bull-off: two bullseyes are a tie");
    expect(tie.isCompeting(0) && tie.isCompeting(2) && !tie.isCompeting(1), "bull-off: only the tied throw again");
    expect(tie.getThrower() == 2, "bull-off: in reverse order");
    tie.record(kOuterBull);
    tie.undo();
    expect(tie.getThrower() == 2 && tie.canUndo(), "bull-off: undo takes the dart back");
    tie.record(kOuterBull);
    tie.record(kMiss);
    expect(tie.getWinner() == 2 && tie.getOrder() == std::vector<int>({ 2, 0, 1 }), "bull-off: decided in round 2");

    // Players 1 and 3 tie, player 2 is furthest; 1 wins the rethrow: 3 is
    // second, 2 last -- not round the table from 1.
    BullOff rethrow;
    rethrow.start(3);
    rethrow.record(kOuterBull);
    rethrow.record(s(20), 90.0);
    rethrow.record(kOuterBull);
    rethrow.record(s(5), 40.0); // player 3 first in the rethrow
    rethrow.record(kOuterBull);
    expect(rethrow.getWinner() == 0 && rethrow.getOrder() == std::vector<int>({ 0, 2, 1 }),
           "bull-off: the loser of a rethrow plays before those out earlier");

    BullOff ranked;
    ranked.start(4);
    ranked.record(s(1), 70.0);
    ranked.record(s(2), 90.0);
    ranked.record(kInnerBull);
    ranked.record(s(3), 50.0);
    expect(ranked.getOrder() == std::vector<int>({ 2, 3, 0, 1 }), "bull-off: the others by how close they came");

    BullOff byHand;
    byHand.start(4);
    byHand.record(kOuterBull);
    byHand.record(kMiss);
    byHand.record(kOuterBull);
    byHand.record(s(4), 60.0);
    byHand.decide(2);
    expect(byHand.getOrder() == std::vector<int>({ 2, 0, 3, 1 }),
           "bull-off: decided by hand, the other tied player comes next");

    BullOff keypad;
    keypad.start(2);
    keypad.record(s(20));
    keypad.record(s(1));
    expect(keypad.isRunning(), "bull-off: without distances two singles can't be told apart");
    keypad.decide(1);
    expect(keypad.getWinner() == 1, "bull-off: it can be decided by hand");

    BullOff sameDistance;
    sameDistance.start(2);
    sameDistance.record(s(20), 40.2);
    sameDistance.record(s(1), 40.0);
    expect(sameDistance.isRunning(), "bull-off: practically the same distance is a tie");
}

void testX01MasterIn()
{
    X01Game game;
    GameConfig config = configFor(GameType::X01);
    config.checkInRule = CheckInRule::MasterIn;
    game.startGame({ "Alice" }, config);

    game.recordThrow(s(20));
    expect(score(game, 0) == 501, "master in: a single doesn't open");
    game.recordThrow(t(20));
    expect(score(game, 0) == 441, "master in: a treble opens and counts");
    expect(game.getTargetText().empty(), "master in: no check-in target once in");
}

void testX01BustRevertsOpening()
{
    X01Game game;
    GameConfig config = configFor(GameType::X01);
    config.startingScore = 40;
    config.checkInRule = CheckInRule::DoubleIn;
    game.startGame({ "Alice", "Bob" }, config);

    game.recordThrow(d(10)); // in, 20 left
    expect(game.recordThrow(t(20)) == ThrowOutcome::Bust, "bust after opening in the same turn");
    expect(score(game, 0) == 40, "bust restores the score before the turn");
    expect(!game.isCheckedIn(0), "bust voids the opening double of the turn too");
    expect(game.getTurnNote() == "BUST", "the turn note says BUST");
}

void testX01OpeningDartCanFinish()
{
    X01Game game;
    GameConfig config = configFor(GameType::X01);
    config.startingScore = 40;
    config.checkInRule = CheckInRule::DoubleIn;
    game.startGame({ "Alice" }, config);
    expect(game.recordThrow(d(20)) == ThrowOutcome::Checkout, "the opening double can be the finishing double");
    expect(game.getState() == GameState::MatchFinished, "match won with one dart");
}

void testX01OutRulesOnOne()
{
    X01Game master;
    GameConfig config = configFor(GameType::X01);
    config.startingScore = 21;
    config.checkoutRule = CheckoutRule::MasterOut;
    master.startGame({ "Alice" }, config);
    expect(master.recordThrow(s(20)) == ThrowOutcome::Bust, "master out: 1 left is a bust");

    X01Game straight;
    config.checkoutRule = CheckoutRule::StraightOut;
    straight.startGame({ "Alice" }, config);
    expect(straight.recordThrow(s(20)) == ThrowOutcome::Scored, "straight out: 1 left is fine");
    expect(straight.recordThrow(s(1)) == ThrowOutcome::Checkout, "straight out: S1 finishes");
}

void testX01CustomStartAndCheckoutAttempt()
{
    X01Game game;
    GameConfig config = configFor(GameType::X01);
    config.startingScore = 1001;
    game.startGame({ "Alice" }, config);
    expect(score(game, 0) == 1001, "any starting score works");
    expect(!game.isCheckoutAttempt(), "1001 is no checkout attempt");

    GameConfig small = configFor(GameType::X01);
    small.startingScore = 32;
    small.checkInRule = CheckInRule::DoubleIn;
    game.startGame({ "Alice" }, small);
    expect(!game.isCheckoutAttempt(), "not in yet: no checkout attempt even on 32");
    game.recordThrow(d(8)); // in, 16 left
    expect(game.isCheckoutAttempt(), "16 left and in: a checkout attempt");
}

// --- Cricket ---------------------------------------------------------------

void testCricketMarksAndPoints()
{
    CricketGame game;
    game.startGame({ "Alice", "Bob" }, configFor(GameType::Cricket));

    game.recordThrow(s(14));
    expect(game.getMarks(0, 0) == 0 && score(game, 0) == 0, "numbers below 15 do nothing");
    game.recordThrow(d(20));
    expect(game.getMarks(0, 5) == 2, "a double is two marks");
    game.recordThrow(t(20));
    expect(game.getMarks(0, 5) == 3, "marks stop at three");
    expect(score(game, 0) == 40, "the two extra marks score 2 x 20 while Bob hasn't closed the 20");
    game.endTurn();

    turn(game, { t(20), kOuterBull, kInnerBull });
    expect(game.getMarks(1, 5) == 3 && score(game, 1) == 0, "Bob closes the 20 without points");
    expect(game.getMarks(1, 6) == 3, "outer bull one mark, inner bull two");
    expect(game.isTargetDead(5), "the 20 is closed by everyone");

    game.recordThrow(t(20));
    expect(score(game, 0) == 40, "no points on a number everyone has closed");
    game.recordThrow(kInnerBull);
    expect(game.getMarks(0, 6) == 2 && score(game, 0) == 40, "Alice's bull marks");
    game.recordThrow(kInnerBull);
    expect(game.getMarks(0, 6) == 3 && score(game, 0) == 40, "Bob closed the bull: Alice's extra mark doesn't score");
}

void testCricketStandardWin()
{
    CricketGame game;
    game.startGame({ "Alice", "Bob" }, configFor(GameType::Cricket));

    turn(game, { kMiss, kMiss, kMiss });
    turn(game, { t(20), t(20), kMiss }); // Bob: 20 closed, 60 points
    expect(score(game, 1) == 60, "Bob scores 60 on his own 20");
    turn(game, { t(15), t(16), t(17) });
    turn(game, { kMiss, kMiss, kMiss });
    turn(game, { t(18), t(19), t(20) });
    turn(game, { kMiss, kMiss, kMiss });
    game.recordThrow(kInnerBull);
    game.recordThrow(kOuterBull);
    expect(game.hasClosedAll(0), "Alice has closed everything");
    expect(game.getState() == GameState::InProgress, "closing everything while behind on points doesn't win");
    game.recordThrow(t(15)); // 45 points, Bob hasn't closed the 15
    game.endTurn();
    turn(game, { kMiss, kMiss, kMiss });
    game.recordThrow(s(15)); // 60 = Bob's 60
    expect(game.getState() == GameState::MatchFinished, "all closed with equal points wins");
    expect(game.getLastLegWinnerIndex() == 0, "Alice won");
}

void testCricketCutThroat()
{
    CricketGame game;
    GameConfig config = configFor(GameType::Cricket);
    config.cricketMode = CricketMode::CutThroat;
    game.startGame({ "Alice", "Bob", "Carol" }, config);

    game.recordThrow(t(20));
    game.recordThrow(t(20));
    expect(score(game, 0) == 0, "cut-throat: the thrower gets nothing");
    expect(score(game, 1) == 60 && score(game, 2) == 60, "cut-throat: every open opponent gets the points");
    game.endTurn();
    turn(game, { t(20), kMiss, kMiss }); // Bob closes 20
    game.endTurn();                      // Carol skips
    game.recordThrow(s(20));
    expect(score(game, 1) == 60 && score(game, 2) == 80, "only opponents who haven't closed the number get points");
}

void testCricketCutThroatWinAndNoScore()
{
    CricketGame cut;
    GameConfig config = configFor(GameType::Cricket);
    config.cricketMode = CricketMode::CutThroat;
    cut.startGame({ "Alice", "Bob" }, config);
    turn(cut, { t(15), t(16), t(17) });
    turn(cut, { kMiss, kMiss, kMiss });
    turn(cut, { t(18), t(19), t(20) });
    turn(cut, { kMiss, kMiss, kMiss });
    cut.recordThrow(kInnerBull);
    cut.recordThrow(kOuterBull);
    expect(cut.getState() == GameState::MatchFinished, "cut-throat: all closed with the lowest score wins");

    CricketGame none;
    config.cricketMode = CricketMode::NoScore;
    none.startGame({ "Alice", "Bob" }, config);
    none.recordThrow(t(20));
    none.recordThrow(t(20));
    expect(score(none, 0) == 0 && score(none, 1) == 0, "no score: nobody gets points");
    expect(none.getScoreText(0) == "1/7", "no score: the score shows the closed numbers");
}

void testCricketSoloAndUndo()
{
    CricketGame game;
    game.startGame({ "Alice" }, configFor(GameType::Cricket));
    game.recordThrow(t(20));
    game.recordThrow(t(20));
    expect(score(game, 0) == 0, "solo: no open opponent, no points");
    game.undoLastThrow();
    game.undoLastThrow();
    expect(game.getMarks(0, 5) == 0, "undo removes the marks");
    turn(game, { t(15), t(16), t(17) });
    turn(game, { t(18), t(19), t(20) });
    game.recordThrow(kInnerBull);
    expect(game.getState() == GameState::InProgress, "solo: the bull isn't closed yet");
    game.recordThrow(kOuterBull);
    expect(game.getState() == GameState::MatchFinished, "solo: closing everything wins");
}

// --- Around the Clock ------------------------------------------------------

void testAroundTheClockAny()
{
    AroundTheClockGame game;
    game.startGame({ "Alice", "Bob" }, configFor(GameType::AroundTheClock));

    expect(game.getScoreText(0) == "1" && game.getTargetText() == "1", "starts on the 1");
    game.recordThrow(s(2));
    expect(game.getNextTarget(0) == 1, "out of order doesn't count");
    game.recordThrow(t(1));
    expect(game.getNextTarget(0) == 2, "any segment of the target counts once");
    game.recordThrow(d(2));
    expect(game.getNextTarget(0) == 3 && game.getPlayerDetail(0) == "2/21", "progress 2 of 21 with the bull");
    game.endTurn();

    for (int number = 1; number <= 20; number += 3) {
        turn(game, { s(number), s(number + 1), s(number + 2) });
        if (game.getState() != GameState::InProgress) {
            break;
        }
        turn(game, { kMiss, kMiss, kMiss });
    }
    expect(game.getNextTarget(1) == 25 && game.getScoreText(1) == "Bull", "after the 20 comes the bull");
    expect(game.getState() == GameState::InProgress, "not finished before the bull");
    game.recordThrow(s(20));
    game.recordThrow(kOuterBull);
    expect(game.getState() == GameState::MatchFinished && game.getLastLegWinnerIndex() == 1, "the bull finishes");
}

void testAroundTheClockFastAndNoBull()
{
    AroundTheClockGame game;
    GameConfig config = configFor(GameType::AroundTheClock);
    config.aroundTheClockMode = AroundTheClockMode::Fast;
    game.startGame({ "Alice" }, config);
    game.recordThrow(d(1));
    expect(game.getNextTarget(0) == 3, "fast: a double moves on two numbers");
    game.recordThrow(t(3));
    expect(game.getNextTarget(0) == 6, "fast: a treble moves on three numbers");

    GameConfig noBull = configFor(GameType::AroundTheClock);
    noBull.aroundTheClockMode = AroundTheClockMode::Fast;
    noBull.aroundTheClockBull = false;
    game.startGame({ "Alice" }, noBull);
    expect(game.getTargetCount() == 20, "without the bull there are 20 targets");
    for (int number = 1; number <= 18; number += 6) {
        turn(game, { t(number), t(number + 3), kMiss });
    }
    expect(game.getNextTarget(0) == 19, "fast trebles to 19");
    game.recordThrow(t(19));
    expect(game.getState() == GameState::MatchFinished, "a fast treble past the 20 finishes without the bull");

    GameConfig withBull = configFor(GameType::AroundTheClock);
    withBull.aroundTheClockMode = AroundTheClockMode::Fast;
    game.startGame({ "Alice" }, withBull);
    for (int number = 1; number <= 18; number += 6) {
        turn(game, { t(number), t(number + 3), kMiss });
    }
    game.recordThrow(t(19));
    expect(game.getNextTarget(0) == 25, "a fast treble can't skip the bull");
}

void testAroundTheClockRingModes()
{
    AroundTheClockGame game;
    GameConfig config = configFor(GameType::AroundTheClock);
    config.aroundTheClockMode = AroundTheClockMode::Doubles;
    game.startGame({ "Alice" }, config);
    expect(game.getTargetText() == "D1", "doubles: the target shows the double");
    game.recordThrow(s(1));
    game.recordThrow(t(1));
    expect(game.getNextTarget(0) == 1, "doubles: single and treble don't count");
    game.recordThrow(d(1));
    expect(game.getNextTarget(0) == 2, "doubles: the double counts once");

    config.aroundTheClockMode = AroundTheClockMode::Trebles;
    game.startGame({ "Alice" }, config);
    game.recordThrow(d(1));
    game.recordThrow(t(1));
    expect(game.getNextTarget(0) == 2 && game.getTargetText() == "T2", "trebles: only the treble counts");

    config.aroundTheClockMode = AroundTheClockMode::Singles;
    game.startGame({ "Alice" }, config);
    game.recordThrow(t(1));
    game.recordThrow(s(1));
    expect(game.getNextTarget(0) == 2, "singles: only the single counts");
}

// --- Shanghai --------------------------------------------------------------

void testShanghaiScoring()
{
    ShanghaiGame game;
    game.startGame({ "Alice", "Bob" }, configFor(GameType::Shanghai));
    expect(game.getRoundLimit() == 7 && game.getTargetText() == "1", "7 rounds, round 1 aims at the 1");
    game.recordThrow(t(2));
    game.recordThrow(s(1));
    game.recordThrow(d(1));
    expect(score(game, 0) == 3, "only the round's number scores (S1 + D1)");
    game.endTurn();
    turn(game, { t(1), kMiss, kMiss });
    expect(game.getRound() == 2 && game.getTargetText() == "2", "round 2 after everyone threw");
    game.recordThrow(t(2));
    expect(score(game, 0) == 9, "T2 in round 2 scores 6");
}

void testShanghaiInstantWin()
{
    ShanghaiGame game;
    game.startGame({ "Alice", "Bob" }, configFor(GameType::Shanghai));
    game.recordThrow(t(1));
    game.recordThrow(s(1));
    expect(game.recordThrow(d(1)) == ThrowOutcome::Checkout, "single, double and treble of 1: Shanghai");
    expect(game.getState() == GameState::MatchFinished && game.getLastLegWinnerIndex() == 0, "a Shanghai wins at once");
    expect(game.getTurnNote() == "SHANGHAI!", "the turn note says SHANGHAI");
}

void testShanghaiEndOfRoundsAndDraw()
{
    ShanghaiGame game;
    GameConfig config = configFor(GameType::Shanghai);
    config.rounds = 2;
    game.startGame({ "Alice", "Bob" }, config);
    turn(game, { s(1), kMiss, kMiss });
    turn(game, { d(1), kMiss, kMiss });
    turn(game, { s(2), kMiss, kMiss });
    game.recordThrow(kMiss);
    game.recordThrow(kMiss);
    expect(game.getState() == GameState::InProgress, "the leg runs until the last dart of the last round");
    game.recordThrow(kMiss);
    expect(game.getState() == GameState::MatchFinished, "after the last round the match is over");
    expect(game.getLastLegWinnerIndex() == 0, "Alice wins with 3 (S1, S2) against 2 (D1)");

    ShanghaiGame tie;
    tie.startGame({ "Alice", "Bob" }, config);
    turn(tie, { s(1), kMiss, kMiss });
    turn(tie, { s(1), kMiss, kMiss });
    turn(tie, { kMiss, kMiss, kMiss });
    turn(tie, { kMiss, kMiss, kMiss });
    expect(tie.getState() == GameState::LegFinished && tie.isLastLegDrawn(), "a tie is a drawn leg");
    expect(tie.getLegsWon(0) == 0 && tie.getLegsWon(1) == 0, "nobody gets a drawn leg");
    tie.startNextLeg();
    expect(tie.getState() == GameState::InProgress && tie.getCurrentPlayerIndex() == 1, "the next leg starts with Bob");
    expect(score(tie, 0) == 0 && tie.getRound() == 1, "the scores and rounds start over");
}

// --- Elimination -----------------------------------------------------------

void testEliminationSendBack()
{
    EliminationGame game;
    GameConfig config = configFor(GameType::Elimination);
    config.checkoutRule = CheckoutRule::StraightOut;
    game.startGame({ "Alice", "Bob" }, config);
    expect(score(game, 0) == 0 && game.getPlayerDetail(0) == "301 to go", "counting up from 0 to 301");
    turn(game, { t(20), kMiss, kMiss }); // Alice 60
    game.recordThrow(t(20));             // Bob 60 = Alice
    expect(score(game, 0) == 0 && score(game, 1) == 60, "landing on Alice's score sends her back to 0");
    expect(game.getTurnNote() == "Alice back to 0", "the turn note names who was sent back");
}

void testEliminationBustAndFinish()
{
    EliminationGame game;
    GameConfig config = configFor(GameType::Elimination);
    config.checkoutRule = CheckoutRule::StraightOut;
    config.targetScore = 101;
    game.startGame({ "Alice", "Bob" }, config);
    turn(game, { t(20), d(10), kMiss }); // Alice 80
    turn(game, { t(20), kMiss, kMiss }); // Bob 60
    game.recordThrow(s(1));              // Alice 81
    expect(game.recordThrow(t(20)) == ThrowOutcome::Bust, "going over the target is a bust");
    expect(score(game, 0) == 80, "a bust restores the score before the turn");
    game.endTurn();
    game.recordThrow(s(20)); // Bob 80 = Alice
    expect(score(game, 0) == 0, "sent back after the bust");
    game.recordThrow(s(1));
    expect(game.recordThrow(s(20)) == ThrowOutcome::Checkout, "exactly the target wins");
    expect(game.getState() == GameState::MatchFinished && game.getLastLegWinnerIndex() == 1, "Bob won");

    EliminationGame doubleOut;
    config.checkoutRule = CheckoutRule::DoubleOut;
    config.targetScore = 40;
    doubleOut.startGame({ "Alice" }, config);
    expect(doubleOut.recordThrow(s(20)) == ThrowOutcome::Scored, "double out: 20 of 40");
    expect(doubleOut.recordThrow(s(20)) == ThrowOutcome::Bust, "double out: a single onto the target is a bust");
    doubleOut.endTurn();
    doubleOut.recordThrow(s(20));
    expect(doubleOut.recordThrow(d(10)) == ThrowOutcome::Checkout, "double out: D10 onto the target wins");
}

// --- Highscore -------------------------------------------------------------

void testHighscore()
{
    HighscoreGame game;
    GameConfig config = configFor(GameType::Highscore);
    expect(game.getRoundLimit() == 10, "10 rounds by default");
    config.rounds = 2;
    game.startGame({ "Alice", "Bob" }, config);
    turn(game, { t(20), t(20), t(20) });
    turn(game, { t(19), t(19), t(19) });
    turn(game, { kInnerBull, kMiss, kMiss });
    expect(score(game, 0) == 230, "every point counts");
    game.recordThrow(t(20));
    game.recordThrow(t(20));
    expect(game.getState() == GameState::InProgress, "Bob has one dart left");
    game.recordThrow(t(20));
    expect(game.getState() == GameState::MatchFinished, "over after the last round");
    expect(game.getLastLegWinnerIndex() == 1, "Bob wins with 351 against 230");

    game.startGame({ "Alice", "Bob" }, config);
    turn(game, { s(20) });
    turn(game, { s(20) });
    turn(game, { s(1) });
    game.recordThrow(s(1));
    game.endTurn(); // ended early: still the end of the last round
    expect(game.getState() == GameState::LegFinished && game.isLastLegDrawn(), "a tie after ending early is a draw");
}

// --- Killer ----------------------------------------------------------------

void testKillerNumbers()
{
    KillerGame game;
    game.setSeed(7);
    GameConfig config = configFor(GameType::Killer);
    game.startGame({ "Alice" }, config);
    expect(game.getState() == GameState::NotStarted, "Killer needs two players");

    game.startGame({ "A", "B", "C", "D" }, config);
    bool distinct = true;
    for (int i = 0; i < 4; ++i) {
        expect(game.getNumber(i) >= 1 && game.getNumber(i) <= 20, "numbers are 1-20");
        expect(game.getLives(i) == 3 && !game.isKiller(i), "3 lives, nobody is a killer");
        for (int j = 0; j < i; ++j) {
            distinct = distinct && game.getNumber(i) != game.getNumber(j);
        }
    }
    expect(distinct, "every player has a different number");
}

void testKillerPlay()
{
    KillerGame game;
    game.setSeed(42);
    GameConfig config = configFor(GameType::Killer);
    config.lives = 2;
    game.startGame({ "Alice", "Bob", "Carol" }, config);
    const int alice = game.getNumber(0);
    const int bob = game.getNumber(1);
    const int carol = game.getNumber(2);

    expect(game.getTargetText() == "D" + std::to_string(alice), "the target is the own double");
    game.recordThrow(d(bob));
    expect(game.getLives(1) == 2, "not a killer yet: hitting Bob's double does nothing");
    game.recordThrow(s(alice));
    game.recordThrow(t(alice));
    expect(!game.isKiller(0), "single and treble of the own number don't make a killer");
    game.endTurn();
    turn(game, { kMiss, kMiss, kMiss });
    turn(game, { kMiss, kMiss, kMiss });

    game.recordThrow(d(alice));
    expect(game.isKiller(0) && game.getTurnNote() == "KILLER!", "the own double makes Alice a killer");
    expect(game.getPlayerDetail(0) == "Number " + std::to_string(alice) + " · Killer", "the detail shows it");
    game.recordThrow(d(bob));
    expect(game.getLives(1) == 1, "the killer takes a life from Bob");
    game.recordThrow(d(bob));
    expect(game.getLives(1) == 0 && game.isPlayerOut(1), "Bob is out");
    expect(game.getPlayerDetail(1) == "Out", "Bob's detail says out");
    game.endTurn();
    expect(game.getCurrentPlayerIndex() == 2, "Bob is skipped");

    game.recordThrow(d(carol));
    game.recordThrow(d(carol));
    expect(game.getLives(2) == 1, "a killer hitting the own double loses a life");
    game.recordThrow(d(carol));
    expect(game.getState() == GameState::MatchFinished, "Carol killed herself: Alice is the last one left");
    expect(game.getLastLegWinnerIndex() == 0, "Alice wins");

    game.undoLastThrow();
    expect(game.getState() == GameState::InProgress && game.getLives(2) == 1, "undo brings Carol back");
}

void testKillerSelfOutEndsTurn()
{
    KillerGame game;
    game.setSeed(3);
    GameConfig config = configFor(GameType::Killer);
    config.lives = 1;
    game.startGame({ "Alice", "Bob", "Carol" }, config);
    game.recordThrow(d(game.getNumber(0)));
    game.recordThrow(d(game.getNumber(0)));
    expect(game.isPlayerOut(0) && game.isTurnComplete(), "out during the own turn: the turn is over");
    game.endTurn();
    turn(game, { kMiss, kMiss, kMiss });
    turn(game, { kMiss, kMiss, kMiss });
    expect(game.getCurrentPlayerIndex() == 1, "Alice is skipped from then on");
}

// --- Splitscore ------------------------------------------------------------

void testSplitscore()
{
    SplitscoreGame game;
    game.startGame({ "Alice", "Bob" }, configFor(GameType::Splitscore));
    expect(score(game, 0) == 40 && game.getTargetText() == "15", "start with 40, aim at the 15");
    turn(game, { s(20), t(20), kMiss });
    expect(score(game, 0) == 20, "no hit on the target: the score is halved");
    turn(game, { t(15), kMiss, kMiss });
    expect(score(game, 1) == 85, "T15 adds 45");

    turn(game, { s(16), kMiss, kMiss }); // Alice 36
    game.recordThrow(s(1));
    game.recordThrow(s(2));
    game.recordThrow(s(3));
    expect(score(game, 1) == 85 / 2, "halved rounded down (85 -> 42)");
    expect(game.getTurnNote() == "HALVED", "the turn note says halved");
    game.undoLastThrow();
    expect(score(game, 1) == 85 && game.getTurnNote().empty(), "undoing the last dart undoes the halving");
    game.recordThrow(s(16));
    expect(score(game, 1) == 101, "a hit with the last dart: no halving");
    game.endTurn();

    expect(game.getTargetText() == "Any double", "round 3: any double");
    turn(game, { d(3), kInnerBull, s(20) }); // 36 + 6 + 50
    expect(score(game, 0) == 92, "any double, the bullseye too");
    turn(game, { kMiss, kMiss, kMiss });
    turn(game, { kMiss }); // round 4 (17): ended early, halved
    expect(score(game, 0) == 46, "a turn ended early without a hit is halved");
}

void testSplitscoreFullGame()
{
    SplitscoreGame game;
    game.startGame({ "Alice" }, configFor(GameType::Splitscore));
    turn(game, { s(15) });           // 55
    turn(game, { s(16) });           // 71
    turn(game, { t(20) });           // any double: miss -> 35
    turn(game, { d(17) });           // 69
    turn(game, { s(18) });           // 87
    expect(game.getTargetText() == "Any treble", "round 6: any treble");
    turn(game, { t(1) });            // 90
    turn(game, { s(19) });           // 109
    turn(game, { s(20) });           // 129
    expect(game.getTargetText() == "Bull", "round 9: bull");
    game.recordThrow(kOuterBull);    // 154
    game.recordThrow(kMiss);
    game.recordThrow(kMiss);
    expect(score(game, 0) == 154, "the whole solo game adds up");
    expect(game.getState() == GameState::MatchFinished, "over after the bull round");
}

// --- Shared behaviour --------------------------------------------------------

void testLegsAndStarterForRoundGames()
{
    HighscoreGame game;
    GameConfig config = configFor(GameType::Highscore);
    config.rounds = 1;
    config.legsToWinSet = 2;
    game.startGame({ "Alice", "Bob" }, config);
    turn(game, { t(20) });
    turn(game, { s(1) });
    expect(game.getState() == GameState::LegFinished && game.getLegsWon(0) == 1, "Alice wins leg 1");
    game.startNextLeg();
    expect(game.getCurrentPlayerIndex() == 1, "Bob starts leg 2");
    turn(game, { s(1) });
    expect(game.getState() == GameState::InProgress && game.getRound() == 1, "still round 1 when Alice is up");
    turn(game, { t(20) });
    expect(game.getState() == GameState::MatchFinished && game.getLastLegWinnerIndex() == 0, "Alice wins 2-0");
}

void testRoundCounting()
{
    HighscoreGame game;
    game.startGame({ "A", "B", "C" }, configFor(GameType::Highscore));
    expect(game.getRound() == 1, "round 1 at the start");
    turn(game, { kMiss });
    turn(game, { kMiss });
    expect(game.getRound() == 1, "still round 1 for the third player");
    turn(game, { kMiss });
    expect(game.getRound() == 2 && game.getCurrentPlayerIndex() == 0, "round 2 starts with the first player");
}

// --- Bob's 27 --------------------------------------------------------------

void testBobs27Scoring()
{
    Bobs27Game game;
    game.startGame({ "Alice", "Bob" }, configFor(GameType::Bobs27));
    expect(score(game, 0) == 27 && game.getTargetText() == "D1", "bob's 27: start with 27, aim at D1");
    turn(game, { d(1), d(1), kMiss });
    expect(score(game, 0) == 31, "bob's 27: each D1 adds 2");
    turn(game, { s(1), t(1), kMiss });
    expect(score(game, 1) == 25, "bob's 27: no double 1 takes 2 away");
    expect(game.getTargetText() == "D2", "bob's 27: round 2 aims at D2");
    turn(game, { kMiss, kMiss, kMiss });
    expect(score(game, 0) == 27, "bob's 27: a missed D2 takes 4 away");
    turn(game, { d(2) });
    expect(score(game, 1) == 29, "bob's 27: a turn ended early after a hit loses nothing");
}

void testBobs27OutAndUndo()
{
    Bobs27Game game;
    game.startGame({ "Alice" }, configFor(GameType::Bobs27));
    for (int round = 1; round <= 4; ++round) {
        turn(game, { kMiss, kMiss, kMiss }); // 25, 21, 15, 7
    }
    expect(score(game, 0) == 7 && game.getState() == GameState::InProgress, "bob's 27: 7 left after four misses");
    game.recordThrow(kMiss);
    game.recordThrow(kMiss);
    game.recordThrow(kMiss);
    expect(score(game, 0) == -3 && game.isPlayerOut(0) && game.getTurnNote() == "OUT",
           "bob's 27: below 0 is out");
    expect(game.getState() == GameState::MatchFinished, "bob's 27: alone and out ends the game");
    game.undoLastThrow();
    expect(score(game, 0) == 7 && !game.isPlayerOut(0) && game.getState() == GameState::InProgress,
           "bob's 27: undo brings the player back");
}

void testBobs27OthersPlayOn()
{
    Bobs27Game game;
    game.startGame({ "Alice", "Bob" }, configFor(GameType::Bobs27));
    for (int round = 1; round <= 5; ++round) {
        turn(game, { kMiss, kMiss, kMiss });
        turn(game, { d(round) });
    }
    expect(game.isPlayerOut(0) && !game.isPlayerOut(1), "bob's 27: Alice is out after five missed rounds");
    expect(game.getRound() == 6 && game.getCurrentPlayerIndex() == 1 && game.getTargetText() == "D6",
           "bob's 27: Bob plays on alone");
}

void testBobs27FullGame()
{
    Bobs27Game game;
    game.startGame({ "Alice" }, configFor(GameType::Bobs27));
    for (int round = 1; round <= 20; ++round) {
        turn(game, { d(round) });
    }
    expect(score(game, 0) == 27 + 420 && game.getTargetText() == "Bull", "bob's 27: D1-D20 add 420, then the bull");
    game.recordThrow(kOuterBull);
    expect(score(game, 0) == 447, "bob's 27: the outer bull isn't the double bull");
    game.recordThrow(kInnerBull);
    game.recordThrow(kMiss);
    expect(score(game, 0) == 497 && game.getState() == GameState::MatchFinished && game.getLastLegWinnerIndex() == 0,
           "bob's 27: the bullseye adds 50 and the game ends after the bull round");
}

// --- 121 Checkout ----------------------------------------------------------

void testCheckout121Tries()
{
    Checkout121Game game;
    game.startGame({ "Alice" }, configFor(GameType::Checkout121));
    expect(score(game, 0) == 121 && game.getTargetText() == "121 · 1/3", "121: first try at 121, turn 1 of 3");
    turn(game, { t(20), t(11), kMiss }); // 28 left
    expect(score(game, 0) == 28 && game.getTargetText() == "121 · 2/3", "121: second turn of the try");
    game.recordThrow(d(14));
    expect(game.isTurnComplete() && game.getTurnNote() == "CHECKOUT", "121: checked out, the turn ends");
    expect(score(game, 0) == 122 && game.getTarget(0) == 122 && game.getCheckouts(0) == 1
               && game.getBestTarget(0) == 121,
           "121: the next target is one higher");
    game.endTurn();
    expect(game.getTargetText() == "122 · 1/3", "121: a new try starts");

    turn(game, { t(20), t(20), s(1) }); // 122 - 121 = 1 left: bust
    expect(score(game, 0) == 122, "121: 1 left is a bust, the turn doesn't count");
    turn(game, { t(20), t(17), s(11) }); // 0 without a double
    expect(score(game, 0) == 122, "121: 0 without a double is a bust");
    game.recordThrow(s(20));
    game.recordThrow(kMiss);
    game.recordThrow(kMiss);
    expect(game.getTurnNote() == "MISSED" && score(game, 0) == 121 && game.getTarget(0) == 121,
           "121: not checked out in 9 darts, one lower");
    game.endTurn();
    for (int i = 0; i < 3; ++i) {
        turn(game, { kMiss, kMiss, kMiss });
    }
    expect(game.getTarget(0) == 121, "121: never below 121");
}

void testCheckout121End()
{
    Checkout121Game game;
    GameConfig config = configFor(GameType::Checkout121);
    config.rounds = 3;
    game.startGame({ "Alice", "Bob" }, config);
    turn(game, { t(20), t(11), kMiss });
    turn(game, { kMiss, kMiss, kMiss });
    turn(game, { d(14) });
    turn(game, { kMiss, kMiss, kMiss });
    turn(game, { kMiss, kMiss, kMiss });
    expect(game.getState() == GameState::InProgress, "121: Bob still has his third turn");
    turn(game, { kMiss, kMiss, kMiss });
    expect(game.getState() == GameState::MatchFinished && game.getLastLegWinnerIndex() == 0,
           "121: after the turns, the most checkouts win");
}

void testFactory()
{
    for (int value = 0; value <= static_cast<int>(GameType::Checkout121); ++value) {
        expect(isValidGameType(value), "game type " + std::to_string(value) + " is valid");
        const auto type = static_cast<GameType>(value);
        expect(createGame(type)->getType() == type, "the factory makes " + gameName(type));
        expect(!gameName(type).empty(), "every game has a name");
    }
    expect(!isValidGameType(-1) && !isValidGameType(10), "out-of-range game types are invalid");
}

} // namespace

int main()
{
    testX01DoubleIn();
    testX01Averages();
    testBullOff();
    testX01MasterIn();
    testX01BustRevertsOpening();
    testX01OpeningDartCanFinish();
    testX01OutRulesOnOne();
    testX01CustomStartAndCheckoutAttempt();
    testCricketMarksAndPoints();
    testCricketStandardWin();
    testCricketCutThroat();
    testCricketCutThroatWinAndNoScore();
    testCricketSoloAndUndo();
    testAroundTheClockAny();
    testAroundTheClockFastAndNoBull();
    testAroundTheClockRingModes();
    testShanghaiScoring();
    testShanghaiInstantWin();
    testShanghaiEndOfRoundsAndDraw();
    testEliminationSendBack();
    testEliminationBustAndFinish();
    testHighscore();
    testKillerNumbers();
    testKillerPlay();
    testKillerSelfOutEndsTurn();
    testSplitscore();
    testSplitscoreFullGame();
    testLegsAndStarterForRoundGames();
    testRoundCounting();
    testBobs27Scoring();
    testBobs27OutAndUndo();
    testBobs27OthersPlayOn();
    testBobs27FullGame();
    testCheckout121Tries();
    testCheckout121End();
    testFactory();

    if (gFailures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cerr << gFailures << " test(s) failed.\n";
    return 1;
}
