#pragma once

#include <string>
#include <vector>
#include <memory>
#include "../core/protocol/DeviceMessage.hpp"
#include "../core/protocol/DeviceCapabilities.hpp"

namespace Dartomat {

class BluetoothManager;

class DeviceManager
{
public:
    DeviceManager();
    ~DeviceManager();
    
    void startDiscovery();
    void stopDiscovery();
    bool connect(const std::string& deviceAddress);
    void disconnect();
    bool isConnected() const;
    const std::vector<std::string>& discoveredDevices() const;
    const ConnectionStatus& connectionStatus() const;
    const DeviceCapabilities& deviceCapabilities() const;
    void sendMessage(const DeviceMessage& message);
    
private:
    std::unique_ptr<BluetoothManager> m_bluetoothManager;
    std::vector<std::string> m_discoveredDevices;
    ConnectionStatus m_connectionStatus;
    DeviceCapabilities m_deviceCapabilities;
};

} // namespace Dartomat
