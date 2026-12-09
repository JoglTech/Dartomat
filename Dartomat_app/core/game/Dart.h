#ifndef DARTOMAT_CORE_GAME_DART_H
#define DARTOMAT_CORE_GAME_DART_H

namespace dartomat::core {

// Which ring of the board a dart landed in.
enum class Ring
{
    Miss,
    Single,
    Double,
    Treble,
    OuterBull,
    InnerBull
};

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
