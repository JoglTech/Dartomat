#include "protocol/DartShorthand.h"

#include <cctype>

namespace dartomat::common {

std::optional<DeviceMessage> parseDartShorthand(const std::string &text)
{
    std::string lower;
    for (const char c : text) {
        lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    if (lower == "takeout") {
        return DeviceMessage::takeout();
    }
    if (lower == "miss") {
        return DeviceMessage::hit(0, Ring::Miss);
    }
    if (lower == "25" || lower == "bull") {
        return DeviceMessage::hit(25, Ring::OuterBull);
    }
    if (lower == "50" || lower == "bullseye") {
        return DeviceMessage::hit(25, Ring::InnerBull);
    }

    // One letter for the ring, then a sector of one or two digits.
    if (lower.size() < 2 || lower.size() > 3 || lower.find_first_not_of("0123456789", 1) != std::string::npos) {
        return std::nullopt;
    }
    const int sector = std::stoi(lower.substr(1));
    if (sector < 1 || sector > 20) {
        return std::nullopt;
    }
    switch (lower[0]) {
    case 's':
        return DeviceMessage::hit(sector, Ring::Single);
    case 'd':
        return DeviceMessage::hit(sector, Ring::Double);
    case 't':
        return DeviceMessage::hit(sector, Ring::Treble);
    default:
        return std::nullopt;
    }
}

} // namespace dartomat::common
