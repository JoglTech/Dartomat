#pragma once

#include <cstdint>

namespace Dartomat {

struct DeviceCapabilities
{
    bool supportsBLE = false;
    bool supportsWiFi = false;
    bool supportsCalibration = false;
    bool supportsFirmwareUpdate = false;
    int protocolVersion = 1;
};

} // namespace Dartomat
