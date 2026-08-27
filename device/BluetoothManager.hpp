#pragma once

#include <string>
#include "../core/protocol/DeviceMessage.hpp"

namespace Dartomat {

class BluetoothManager
{
public:
    BluetoothManager();
    ~BluetoothManager();
    
    void startDiscovery();
    void stopDiscovery();
    bool connect(const std::string& deviceAddress);
    void disconnect();
    bool isConnected() const;
    void sendMessage(const DeviceMessage& message);
    void requestCapabilities();
    void requestDeviceInfo();
    
private:
    bool m_isConnected = false;
};

} // namespace Dartomat
