#ifndef DARTOMAT_CORE_SCORING_SCORINGENGINE_H
#define DARTOMAT_CORE_SCORING_SCORINGENGINE_H

#include "core/game/Dart.h"
#include "core/scoring/Score.h"

namespace dartomat::core {

// Validates a raw device hit (sector + ring) against what's actually
// possible on a dartboard and turns it into a Dart. Used upstream of
// GameEngine: whatever produces raw hits (later, DeviceController) is
// expected to validate them here before calling GameEngine::recordThrow().
class ScoringEngine
{
public:
    ScoringEngine();

    // Sector must follow the same convention as Dart: 1-20 for
    // Single/Double/Treble, exactly 25 for OuterBull/InnerBull, exactly 0
    // for Miss. Anything else yields an invalid Score.
    Score validate(int sector, Ring ring) const;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_SCORING_SCORINGENGINE_H