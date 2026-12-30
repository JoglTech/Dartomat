#ifndef DARTOMAT_CORE_CALLER_CALLER_H
#define DARTOMAT_CORE_CALLER_CALLER_H

#include <string>

#include "core/game/Dart.h"
#include "core/game/GameState.h"

// What the caller says, in English, as a darts caller would. Plain text for
// a speech engine; no Qt.

namespace dartomat::core {

// 0-999 in words: "one hundred and forty".
std::string numberInWords(int number);

// One dart: "Treble twenty", "Double sixteen", "Five", "Bullseye", "Miss".
std::string callDart(const Dart &dart);

// A turn's score: "One hundred and eighty!", "No score".
std::string callTurnScore(int points);

// Whether the caller says "you require" before an X01 turn: under the usual
// double out, for scores that can be finished in one turn (2-170 except 159,
// 162, 163, 165, 166, 168 and 169).
bool callsRequire(int score, CheckoutRule rule);

// "Alice, you require forty", before the turn of a player who can finish.
std::string callRequire(const std::string &name, int score);

} // namespace dartomat::core

#endif // DARTOMAT_CORE_CALLER_CALLER_H
