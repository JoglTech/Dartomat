#include "DartomatProtocol.hpp"
#include <cstring>

namespace Dartomat {

std::vector<uint8_t> DartomatProtocol::serialize(const DeviceMessage& message)
{
    std::vector<uint8_t> bytes;
    bytes.push_back(static_cast<uint8_t>(message.type));
    bytes.push_back(message.version);
    
    uint16_t payloadSize = static_cast<uint16_t>(message.payload.size());
    bytes.push_back(payloadSize & 0xFF);
    bytes.push_back((payloadSize >> 8) & 0xFF);
    
    bytes.insert(bytes.end(), message.payload.begin(), message.payload.end());
    return bytes;
}

DeviceMessage DartomatProtocol::deserialize(const uint8_t* data, size_t size)
{
    DeviceMessage message;
    if (size < 4) return message;
    
    size_t offset = 0;
    message.type = static_cast<DeviceMessageType>(data[offset++]);
    message.version = data[offset++];
    
    uint16_t payloadSize = data[offset] | (data[offset + 1] << 8);
    offset += 2;
    
    if (size >= offset + payloadSize) {
        message.payload.assign(data + offset, data + offset + payloadSize);
    }
    
    return message;
}

DeviceMessage DartomatProtocol::createDartDetectedMessage(const DartDetectedEvent& event)
{
    DeviceMessage message;
    message.type = DeviceMessageType::DartDetected;
    message.version = ProtocolVersion;
    
    uint16_t value = static_cast<uint16_t>(event.value);
    message.payload.push_back(value & 0xFF);
    message.payload.push_back((value >> 8) & 0xFF);
    message.payload.push_back(static_cast<uint8_t>(event.multiplier));
    
    const uint8_t* confidenceBytes = reinterpret_cast<const uint8_t*>(&event.confidence);
    for (int i = 0; i < 8; ++i) {
        message.payload.push_back(confidenceBytes[i]);
    }
    
    const uint8_t* timestampBytes = reinterpret_cast<const uint8_t*>(&event.timestamp);
    for (int i = 0; i < 8; ++i) {
        message.payload.push_back(timestampBytes[i]);
    }
    
    return message;
}

DeviceMessage DartomatProtocol::createDeviceInfoMessage(const DeviceInfo& info)
{
    DeviceMessage message;
    message.type = DeviceMessageType::DeviceInfo;
    message.version = ProtocolVersion;
    return message;
}

DeviceMessage DartomatProtocol::createConnectionStatusMessage(const ConnectionStatus& status)
{
    DeviceMessage message;
    message.type = DeviceMessageType::ConnectionStatus;
    message.version = ProtocolVersion;
    return message;
}

} // namespace Dartomat
