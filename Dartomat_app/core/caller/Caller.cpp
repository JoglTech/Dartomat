#include "core/caller/Caller.h"

#include <array>
#include <cctype>

namespace dartomat::core {

namespace {

const std::array<const char *, 20> kSmall { "zero",    "one",     "two",       "three",    "four",
                                            "five",    "six",     "seven",     "eight",    "nine",
                                            "ten",     "eleven",  "twelve",    "thirteen", "fourteen",
                                            "fifteen", "sixteen", "seventeen", "eighteen", "nineteen" };
const std::array<const char *, 10> kTens { "",      "",      "twenty",  "thirty", "forty",
                                           "fifty", "sixty", "seventy", "eighty", "ninety" };

std::string belowHundred(int number)
{
    if (number < 20) {
        return kSmall[static_cast<std::size_t>(number)];
    }
    std::string words = kTens[static_cast<std::size_t>(number / 10)];
    if (number % 10 != 0) {
        words += std::string("-") + kSmall[static_cast<std::size_t>(number % 10)];
    }
    return words;
}

std::string capitalized(std::string text)
{
    if (!text.empty()) {
        text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    }
    return text;
}

} // namespace

std::string numberInWords(int number)
{
    if (number < 0 || number > 999) {
        return std::to_string(number);
    }
    if (number < 100) {
        return belowHundred(number);
    }
    std::string words = std::string(kSmall[static_cast<std::size_t>(number / 100)]) + " hundred";
    if (number % 100 != 0) {
        words += " and " + belowHundred(number % 100);
    }
    return words;
}

std::string callDart(const Dart &dart)
{
    switch (dart.getRing()) {
    case Ring::Miss:
        return "Miss";
    case Ring::OuterBull:
        return "Outer bull";
    case Ring::InnerBull:
        return "Bullseye";
    case Ring::Single:
        return capitalized(numberInWords(dart.getSector()));
    case Ring::Double:
        return "Double " + numberInWords(dart.getSector());
    case Ring::Treble:
        return "Treble " + numberInWords(dart.getSector());
    }
    return {};
}

std::string callTurnScore(int points)
{
    if (points <= 0) {
        return "No score";
    }
    return capitalized(numberInWords(points)) + (points >= 100 ? "!" : "");
}

bool callsRequire(int score, CheckoutRule rule)
{
    switch (rule) {
    case CheckoutRule::DoubleOut:
        return score >= 2 && score <= 170 && score != 159 && score != 162 && score != 163 && score != 165
            && score != 166 && score != 168 && score != 169;
    case CheckoutRule::StraightOut:
    case CheckoutRule::MasterOut:
        return false;
    }
    return false;
}

std::string callRequire(const std::string &name, int score)
{
    return name + ", you require " + numberInWords(score);
}

} // namespace dartomat::core
