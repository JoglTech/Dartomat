#pragma once

#include "DeviceMessage.hpp"
#include "DeviceCapabilities.hpp"
#include <string>

namespace Dartomat {

class DartomatProtocol
{
public:
    static constexpr int ProtocolVersion = 1;
    
    static std::vector<uint8_t> serialize(const DeviceMessage& message);
    static DeviceMessage deserialize(const uint8_t* data, size_t size);
    static DeviceMessage createDartDetectedMessage(const DartDetectedEvent& event);
    static DeviceMessage createDeviceInfoMessage(const DeviceInfo& info);
    static DeviceMessage createConnectionStatusMessage(const ConnectionStatus& status);
};

} // namespace Dartomat
