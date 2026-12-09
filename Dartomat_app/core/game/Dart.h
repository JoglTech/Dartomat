#ifndef DARTOMAT_CORE_GAME_DART_H
#define DARTOMAT_CORE_GAME_DART_H

#include "board/Ring.h"

namespace dartomat::core {

// The ring type lives in Dartomat_common (shared with the detection);
// the app's code keeps using it as core::Ring.
using Ring = common::Ring;

// A single dart throw: which sector was hit (1-20; ignored for Miss and
// the bull rings) and which ring it landed in.
class Dart
{
public:
    Dart();
    Dart(int sector, Ring ring);

    int getSector() const;
    Ring getRing() const;

    // Point value of this throw, e.g. sector 20 + Treble -> 60,
    // InnerBull -> 50, Miss -> 0.
    int getPoints() const;

    // Whether this throw counts as a "double" for double-out checkout
    // purposes (a real double segment, or the inner bullseye).
    bool isDouble() const;

private:
    int mSector;
    Ring mRing;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_DART_H
