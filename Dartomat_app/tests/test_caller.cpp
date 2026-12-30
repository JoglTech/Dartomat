// Unit tests for core/caller: what the caller says.

#include <iostream>
#include <string>

#include "core/caller/Caller.h"

using namespace dartomat::core;

namespace {

int gFailures = 0;

void expectText(const std::string &actual, const std::string &expected)
{
    if (actual != expected) {
        std::cerr << "FAILED: expected \"" << expected << "\", got \"" << actual << "\"\n";
        ++gFailures;
    }
}

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

} // namespace

int main()
{
    expectText(numberInWords(0), "zero");
    expectText(numberInWords(7), "seven");
    expectText(numberInWords(19), "nineteen");
    expectText(numberInWords(20), "twenty");
    expectText(numberInWords(41), "forty-one");
    expectText(numberInWords(100), "one hundred");
    expectText(numberInWords(140), "one hundred and forty");
    expectText(numberInWords(180), "one hundred and eighty");
    expectText(numberInWords(501), "five hundred and one");

    expectText(callDart(Dart(20, Ring::Treble)), "Treble twenty");
    expectText(callDart(Dart(16, Ring::Double)), "Double sixteen");
    expectText(callDart(Dart(5, Ring::Single)), "Five");
    expectText(callDart(Dart(0, Ring::OuterBull)), "Outer bull");
    expectText(callDart(Dart(0, Ring::InnerBull)), "Bullseye");
    expectText(callDart(Dart(0, Ring::Miss)), "Miss");

    expectText(callTurnScore(180), "One hundred and eighty!");
    expectText(callTurnScore(26), "Twenty-six");
    expectText(callTurnScore(0), "No score");

    expect(callsRequire(170, CheckoutRule::DoubleOut), "170 can be checked out");
    expect(callsRequire(2, CheckoutRule::DoubleOut), "2 can be checked out");
    expect(!callsRequire(169, CheckoutRule::DoubleOut), "169 can't");
    expect(!callsRequire(171, CheckoutRule::DoubleOut), "171 can't");
    expect(!callsRequire(1, CheckoutRule::DoubleOut), "1 can't");
    expect(!callsRequire(40, CheckoutRule::StraightOut), "only double out is called");
    expectText(callRequire("Alice", 40), "Alice, you require forty");

    if (gFailures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cerr << gFailures << " test(s) failed.\n";
    return 1;
}
