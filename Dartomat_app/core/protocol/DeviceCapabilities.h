#ifndef DARTOMAT_CORE_PROTOCOL_DEVICECAPABILITIES_H
#define DARTOMAT_CORE_PROTOCOL_DEVICECAPABILITIES_H

#include <string>
#include <vector>

#include "core/game/Dart.h"

namespace dartomat::core {

// What a connected device reports about itself. There is no real hardware
// yet, so treat this field set as a reasonable starting point rather than
// a fixed spec -- adjust once a real device exists to confirm it against.
struct DeviceCapabilities
{
    std::string deviceId;
    std::string firmwareVersion;
    std::string protocolVersion;
    std::string boardModel;
    int batteryPercent = 0;

    // Which ring types this device can actually distinguish (a cheaper
    // board might not tell inner bull from outer bull, for example).
    std::vector<Ring> supportedRings;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_PROTOCOL_DEVICECAPABILITIES_H