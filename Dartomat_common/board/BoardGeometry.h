#ifndef DARTOMAT_COMMON_BOARD_BOARDGEOMETRY_H
#define DARTOMAT_COMMON_BOARD_BOARDGEOMETRY_H

#include <array>

#include "board/Ring.h"

namespace dartomat::common {

// The measures of a standard steel board, in millimetres from its center.
// (The board drawn in the app is deliberately distorted and has its own.)
inline constexpr double kInnerBullRadius = 6.35;
inline constexpr double kOuterBullRadius = 15.9;
inline constexpr double kTrebleInnerRadius = 99.0;
inline constexpr double kTrebleOuterRadius = 107.0;
inline constexpr double kDoubleInnerRadius = 162.0;
inline constexpr double kDoubleOuterRadius = 170.0;

inline constexpr int kSectorCount = 20;
inline constexpr double kSectorAngle = 360.0 / kSectorCount; // degrees

// Clockwise, starting at the top.
inline constexpr std::array<int, kSectorCount> kSectorOrder { 20, 1, 18, 4, 13, 6, 10, 15, 2, 17,
                                                              3, 19, 7, 16, 8, 11, 14, 9, 12, 5 };

// A place on the board as the player sees it, in millimetres: the bull is
// at (0, 0), x points to the right, y to the 20.
struct BoardPosition
{
    double x = 0;
    double y = 0;
};

// Angle in degrees, clockwise from the middle of the 20.
BoardPosition boardPositionAt(double radius, double angle);

// What a dart at this place scores.
struct BoardField
{
    int sector = 0; // 1-20; 0 for the bulls and outside
    Ring ring = Ring::Miss;
};

BoardField fieldAt(const BoardPosition &position);

} // namespace dartomat::common

#endif // DARTOMAT_COMMON_BOARD_BOARDGEOMETRY_H
