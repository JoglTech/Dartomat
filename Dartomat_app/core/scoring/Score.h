#ifndef DARTOMAT_CORE_SCORING_SCORE_H
#define DARTOMAT_CORE_SCORING_SCORE_H

#include "core/game/Dart.h"

namespace dartomat::core {

// Result of validating a raw device hit (see ScoringEngine): either a
// valid Dart, or nothing if the raw sector/ring combination was not a
// possible hit on a real dartboard.
class Score
{
public:
    // Invalid/empty result.
    Score();

    // Valid result wrapping the given dart.
    explicit Score(const Dart &dart);

    bool isValid() const;

    // Only meaningful when isValid() is true.
    const Dart &getDart() const;

private:
    bool mValid;
    Dart mDart;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_SCORING_SCORE_H