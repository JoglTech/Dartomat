#pragma once

namespace Dartomat {

struct Score
{
    int value = 0;
    explicit Score(int v) : value(v) {}
    operator int() const { return value; }
};

} // namespace Dartomat
