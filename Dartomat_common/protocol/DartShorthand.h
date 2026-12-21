#ifndef DARTOMAT_COMMON_PROTOCOL_DARTSHORTHAND_H
#define DARTOMAT_COMMON_PROTOCOL_DARTSHORTHAND_H

#include <optional>
#include <string>

#include "protocol/DeviceMessage.h"

namespace dartomat::common {

// Turns what a person types on a console into a message (upper or lower
// case): "t20", "d16", "s5", "25"/"bull", "50"/"bullseye", "miss",
// "takeout". Returns std::nullopt for anything else.
std::optional<DeviceMessage> parseDartShorthand(const std::string &text);

} // namespace dartomat::common

#endif // DARTOMAT_COMMON_PROTOCOL_DARTSHORTHAND_H
