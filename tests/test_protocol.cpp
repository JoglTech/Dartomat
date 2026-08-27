#include "../core/protocol/DartomatProtocol.hpp"
#include "../core/protocol/DeviceMessage.hpp"
#include <iostream>

int main()
{
    std::cout << "Running Dartomat Protocol Tests...\n\n";
    
    std::cout << (Dartomat::DartomatProtocol::ProtocolVersion == 1 ? "[PASS] " : "[FAIL] ") << "Protocol version\n";
    
    Dartomat::DeviceMessage msg;
    msg.type = Dartomat::DeviceMessageType::DartDetected;
    msg.version = 1;
    msg.payload = {0x01, 0x02, 0x03, 0x04};
    auto serialized = Dartomat::DartomatProtocol::serialize(msg);
    std::cout << (serialized.size() == 8 ? "[PASS] " : "[FAIL] ") << "Message serialization size\n";
    std::cout << (serialized[0] == 4 ? "[PASS] " : "[FAIL] ") << "Message type in serialized data\n";
    
    uint8_t data[4] = {4, 1, 0, 0};
    auto deserialized = Dartomat::DartomatProtocol::deserialize(data, 4);
    std::cout << (deserialized.type == Dartomat::DeviceMessageType::DartDetected ? "[PASS] " : "[FAIL] ") << "Message deserialization type\n";
    std::cout << (deserialized.version == 1 ? "[PASS] " : "[FAIL] ") << "Message deserialization version\n";
    
    Dartomat::DeviceCapabilities caps;
    std::cout << (!caps.supportsBLE && caps.protocolVersion == 1 ? "[PASS] " : "[FAIL] ") << "DeviceCapabilities defaults\n";
    
    std::cout << "\nAll Dartomat Protocol tests completed.\n";
    return 0;
}
