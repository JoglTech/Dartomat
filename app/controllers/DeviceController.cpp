#include "DeviceController.hpp"

namespace Dartomat {

DeviceController::DeviceController(QObject* parent)
    : QObject(parent)
    , m_deviceManager(std::make_unique<DeviceManager>())
{
}

void DeviceController::startDiscovery()
{
    m_deviceManager->startDiscovery();
    emit discoveringChanged();
}

void DeviceController::stopDiscovery()
{
    m_deviceManager->stopDiscovery();
    emit discoveringChanged();
}

void DeviceController::connectToDevice(const QString& address)
{
    if (m_deviceManager->connect(address.toStdString())) {
        emit connectionChanged();
    } else {
        emit connectionError("Failed to connect to device");
    }
}

void DeviceController::disconnect()
{
    m_deviceManager->disconnect();
    emit connectionChanged();
}

QStringList DeviceController::discoveredDevices() const
{
    QStringList devices;
    for (const auto& device : m_deviceManager->discoveredDevices()) {
        devices << QString::fromStdString(device);
    }
    return devices;
}

bool DeviceController::isConnected() const
{
    return m_deviceManager->isConnected();
}

bool DeviceController::isDiscovering() const
{
    return false;
}

int DeviceController::signalStrength() const
{
    return m_deviceManager->connectionStatus().signalStrength;
}

QString DeviceController::connectionStatusText() const
{
    return m_deviceManager->isConnected() ? "Connected" : "Disconnected";
}

} // namespace Dartomat
