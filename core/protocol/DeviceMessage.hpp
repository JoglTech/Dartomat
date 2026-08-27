#pragma once

#include <cstdint>
#include <vector>

namespace Dartomat {

enum class DeviceMessageType : uint8_t
{
    DeviceInfo,
    DeviceCapabilities,
    ConnectionStatus,
    Calibration,
    DartDetected,
    GameStarted,
    GameEnded,
    Heartbeat,
    Error
};

struct DeviceMessage
{
    DeviceMessageType type;
    uint8_t version = 1;
    std::vector<uint8_t> payload;
};

struct DartDetectedEvent
{
    int value = 0;
    int multiplier = 1;
    double confidence = 0.0;
    uint64_t timestamp = 0;
};

struct DeviceInfo
{
    std::string deviceName;
    std::string manufacturer;
    std::string model;
    std::string firmwareVersion;
    std::string serialNumber;
};

struct ConnectionStatus
{
    bool isConnected = false;
    bool isPaired = false;
    int signalStrength = 0;
};

} // namespace Dartomat
