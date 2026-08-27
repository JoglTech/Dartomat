#pragma once

namespace Dartomat {

/// Represents a single dart throw with value and multiplier
struct Dart
{
    int value = 0;
    int multiplier = 1;
    
    int score() const;
};

} // namespace Dartomat
