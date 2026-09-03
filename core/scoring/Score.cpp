#include "core/scoring/Score.h"

namespace dartomat::core {

Score::Score()
    : mValid(false)
    , mDart()
{
}

Score::Score(const Dart &dart)
    : mValid(true)
    , mDart(dart)
{
}

bool Score::isValid() const
{
    return mValid;
}

const Dart &Score::getDart() const
{
    return mDart;
}

} // namespace dartomat::core