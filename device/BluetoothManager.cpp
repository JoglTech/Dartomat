#include "BluetoothManager.hpp"

namespace Dartomat {

BluetoothManager::BluetoothManager()
{
}

BluetoothManager::~BluetoothManager()
{
    disconnect();
}

void BluetoothManager::startDiscovery()
{
    m_isConnected = false;
}

void BluetoothManager::stopDiscovery()
{
}

bool BluetoothManager::connect(const std::string& deviceAddress)
{
    m_isConnected = false;
    return false;
}

void BluetoothManager::disconnect()
{
    m_isConnected = false;
}

bool BluetoothManager::isConnected() const
{
    return m_isConnected;
}

void BluetoothManager::sendMessage(const DeviceMessage& message)
{
}

void BluetoothManager::requestCapabilities()
{
}

void BluetoothManager::requestDeviceInfo()
{
}

} // namespace Dartomat
