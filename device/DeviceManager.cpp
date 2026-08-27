#include "DeviceManager.hpp"
#include "BluetoothManager.hpp"

namespace Dartomat {

DeviceManager::DeviceManager()
    : m_bluetoothManager(std::make_unique<BluetoothManager>())
{
}

DeviceManager::~DeviceManager()
{
    disconnect();
}

void DeviceManager::startDiscovery()
{
    if (m_bluetoothManager) m_bluetoothManager->startDiscovery();
}

void DeviceManager::stopDiscovery()
{
    if (m_bluetoothManager) m_bluetoothManager->stopDiscovery();
}

bool DeviceManager::connect(const std::string& deviceAddress)
{
    if (m_bluetoothManager) return m_bluetoothManager->connect(deviceAddress);
    return false;
}

void DeviceManager::disconnect()
{
    if (m_bluetoothManager) m_bluetoothManager->disconnect();
    m_connectionStatus.isConnected = false;
}

bool DeviceManager::isConnected() const
{
    return m_connectionStatus.isConnected;
}

const std::vector<std::string>& DeviceManager::discoveredDevices() const
{
    return m_discoveredDevices;
}

const ConnectionStatus& DeviceManager::connectionStatus() const
{
    return m_connectionStatus;
}

const DeviceCapabilities& DeviceManager::deviceCapabilities() const
{
    return m_deviceCapabilities;
}

void DeviceManager::sendMessage(const DeviceMessage& message)
{
    if (m_bluetoothManager) m_bluetoothManager->sendMessage(message);
}

} // namespace Dartomat
