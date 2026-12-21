#include "board/BoardGeometry.h"

#include <cmath>
#include <numbers>

namespace dartomat::common {

BoardPosition boardPositionAt(double radius, double angle)
{
    const double radians = angle * std::numbers::pi / 180.0;
    return { radius * std::sin(radians), radius * std::cos(radians) };
}

BoardField fieldAt(const BoardPosition &position)
{
    const double radius = std::hypot(position.x, position.y);
    if (radius < kInnerBullRadius) {
        return { 0, Ring::InnerBull };
    }
    if (radius < kOuterBullRadius) {
        return { 0, Ring::OuterBull };
    }
    if (radius >= kDoubleOuterRadius) {
        return { 0, Ring::Miss };
    }

    const double angle = std::atan2(position.x, position.y) * 180.0 / std::numbers::pi; // -180 to 180
    const int index = static_cast<int>(std::floor((angle + 360.0 + kSectorAngle / 2) / kSectorAngle)) % kSectorCount;
    BoardField field { kSectorOrder[static_cast<std::size_t>(index)], Ring::Single };
    if (radius >= kDoubleInnerRadius) {
        field.ring = Ring::Double;
    } else if (radius >= kTrebleInnerRadius && radius < kTrebleOuterRadius) {
        field.ring = Ring::Treble;
    }
    return field;
}

} // namespace dartomat::common
