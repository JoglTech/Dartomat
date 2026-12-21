// Unit tests for board/BoardGeometry.

#include <iostream>
#include <string>

#include "board/BoardGeometry.h"

using namespace dartomat::common;

namespace {

int gFailures = 0;

void expectField(double radius, double angle, int sector, Ring ring, const std::string &description)
{
    const BoardField field = fieldAt(boardPositionAt(radius, angle));
    if (field.sector != sector || field.ring != ring) {
        std::cerr << "FAILED: " << description << " (got sector " << field.sector << ", ring "
                  << static_cast<int>(field.ring) << ")\n";
        ++gFailures;
    }
}

} // namespace

int main()
{
    expectField(0, 0, 0, Ring::InnerBull, "the center");
    expectField(6.3, 200, 0, Ring::InnerBull, "edge of the inner bull");
    expectField(6.4, 200, 0, Ring::OuterBull, "just outside the inner bull");
    expectField(16, 0, 20, Ring::Single, "just outside the bull");
    expectField(103, 0, 20, Ring::Treble, "T20");
    expectField(98.9, 0, 20, Ring::Single, "just inside the treble");
    expectField(107.1, 0, 20, Ring::Single, "just outside the treble");
    expectField(166, 0, 20, Ring::Double, "D20");
    expectField(170.1, 0, 0, Ring::Miss, "just outside the double");

    expectField(130, 8.9, 20, Ring::Single, "right end of the 20");
    expectField(130, 9.1, 1, Ring::Single, "left end of the 1");
    expectField(130, -8.9, 20, Ring::Single, "left end of the 20");
    expectField(130, -9.1, 5, Ring::Single, "right end of the 5");
    expectField(130, 90, 6, Ring::Single, "6 is on the right");
    expectField(130, 180, 3, Ring::Single, "3 is at the bottom");
    expectField(130, 270, 11, Ring::Single, "11 is on the left");
    for (int i = 0; i < kSectorCount; ++i) {
        expectField(130, i * kSectorAngle, kSectorOrder[static_cast<std::size_t>(i)], Ring::Single, "sector order");
    }

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All tests passed.\n";
    return 0;
}
