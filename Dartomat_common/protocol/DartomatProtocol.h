#ifndef DARTOMAT_COMMON_PROTOCOL_DARTOMATPROTOCOL_H
#define DARTOMAT_COMMON_PROTOCOL_DARTOMATPROTOCOL_H

#include <optional>
#include <string>

#include "board/Ring.h"
#include "protocol/DeviceMessage.h"

namespace dartomat::common {

// Encodes/decodes the simple line-based text protocol used to talk to the
// physical dart-scoring device. There is no real hardware yet, so this is
// a deliberately simple, human-readable placeholder format:
//
//   HIT <sector> <RING>                                  device -> app
//   CAPABILITIES <id> <fw> <proto> <model> <battery%> <RING,RING,...>
//   HEARTBEAT                                             either direction
//   ERROR <code> <message text>                           device -> app
//   TAKEOUT                                               device -> app
//   PROBLEM <code> <message text>                         device -> app
//   READY                                                 device -> app
//
// ERROR is about a single event. PROBLEM lasts, e.g. no light, until the
// next PROBLEM replaces it or READY ends it.
//
// TAKEOUT means the darts were pulled out of the board; the app takes it
// as "turn over" (GameController::handleBoardTakeout()).
//
// RING is one of MISS/SINGLE/DOUBLE/TREBLE/OUTER_BULL/INNER_BULL.
class DartomatProtocol
{
public:
    DartomatProtocol();

    // Decodes one line of raw protocol text into a DeviceMessage.
    // Returns std::nullopt if the line isn't a recognizable message.
    std::optional<DeviceMessage> decode(const std::string &line) const;

    // Encodes a DeviceMessage into one line of raw protocol text. This
    // phase is receive-only in practice (nothing sends app -> device
    // commands yet), but encode/decode are kept symmetric so the format
    // can be verified by round-tripping, and so DeviceManager has a real
    // hook to call once an app -> device command is actually needed.
    std::string encode(const DeviceMessage &message) const;

private:
    std::optional<Ring> parseRing(const std::string &token) const;
    std::string ringToToken(Ring ring) const;
};

} // namespace dartomat::common

#endif // DARTOMAT_COMMON_PROTOCOL_DARTOMATPROTOCOL_H