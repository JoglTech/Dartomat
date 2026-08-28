#include "core/game/Dart.h"

namespace dartomat::core {

Dart::Dart()
    : mSector(0)
    , mRing(Ring::Miss)
{
}

Dart::Dart(int sector, Ring ring)
    : mSector(sector)
    , mRing(ring)
{
}

int Dart::getSector() const
{
    return mSector;
}

Ring Dart::getRing() const
{
    return mRing;
}

int Dart::getPoints() const
{
    switch (mRing) {
    case Ring::Miss:
        return 0;
    case Ring::Single:
        return mSector;
    case Ring::Double:
        return mSector * 2;
    case Ring::Treble:
        return mSector * 3;
    case Ring::OuterBull:
        return 25;
    case Ring::InnerBull:
        return 50;
    }
    return 0;
}

bool Dart::isDouble() const
{
    return mRing == Ring::Double || mRing == Ring::InnerBull;
}

} // namespace dartomat::core