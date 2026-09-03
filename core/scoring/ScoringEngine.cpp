#include "core/scoring/ScoringEngine.h"

namespace dartomat::core {

ScoringEngine::ScoringEngine() = default;

Score ScoringEngine::validate(int sector, Ring ring) const
{
    switch (ring) {
    case Ring::Miss:
        if (sector != 0) {
            return Score();
        }
        break;
    case Ring::Single:
    case Ring::Double:
    case Ring::Treble:
        if (sector < 1 || sector > 20) {
            return Score();
        }
        break;
    case Ring::OuterBull:
    case Ring::InnerBull:
        if (sector != 25) {
            return Score();
        }
        break;
    }

    return Score(Dart(sector, ring));
}

} // namespace dartomat::core