// Unit tests for core/scoring (Score, ScoringEngine). Plain executable,
// registered with CTest -- no external test framework.

#include <iostream>
#include <string>

#include "core/game/Dart.h"
#include "core/scoring/Score.h"
#include "core/scoring/ScoringEngine.h"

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

void testValidHits()
{
    ScoringEngine engine;

    Score single20 = engine.validate(20, Ring::Single);
    expect(single20.isValid(), "single 20 is a valid hit");
    expect(single20.getDart().getPoints() == 20, "validated single 20 scores 20");

    Score treble20 = engine.validate(20, Ring::Treble);
    expect(treble20.isValid(), "treble 20 is a valid hit");
    expect(treble20.getDart().getPoints() == 60, "validated treble 20 scores 60");

    Score outerBull = engine.validate(25, Ring::OuterBull);
    expect(outerBull.isValid(), "outer bull at sector 25 is valid");
    expect(outerBull.getDart().getPoints() == 25, "validated outer bull scores 25");

    Score innerBull = engine.validate(25, Ring::InnerBull);
    expect(innerBull.isValid(), "inner bull at sector 25 is valid");
    expect(innerBull.getDart().isDouble(), "validated inner bull counts as a double");

    Score miss = engine.validate(0, Ring::Miss);
    expect(miss.isValid(), "a miss at sector 0 is valid");
    expect(miss.getDart().getPoints() == 0, "validated miss scores 0");
}

void testOutOfRangeSectorIsInvalid()
{
    ScoringEngine engine;

    expect(!engine.validate(0, Ring::Single).isValid(), "sector 0 is not a valid single/double/treble segment");
    expect(!engine.validate(21, Ring::Double).isValid(), "sector 21 does not exist on a dartboard");
    expect(!engine.validate(-1, Ring::Treble).isValid(), "a negative sector is invalid");
}

void testBullSectorMustBeCanonical()
{
    ScoringEngine engine;

    expect(!engine.validate(20, Ring::OuterBull).isValid(), "bull hits must report sector 25, not a numbered sector");
    expect(!engine.validate(0, Ring::InnerBull).isValid(), "bull hits must report sector 25, not 0");
}

void testMissSectorMustBeZero()
{
    ScoringEngine engine;

    expect(!engine.validate(5, Ring::Miss).isValid(), "a miss must report sector 0, not a numbered sector");
}

} // namespace

int main()
{
    testValidHits();
    testOutOfRangeSectorIsInvalid();
    testBullSectorMustBeCanonical();
    testMissSectorMustBeZero();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}