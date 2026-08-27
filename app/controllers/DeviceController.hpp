#pragma once

#include <QObject>
#include <memory>
#include "../../device/DeviceManager.hpp"

namespace Dartomat {

class DeviceController : public QObject
{
    Q_OBJECT
    
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectionChanged)
    Q_PROPERTY(bool discovering READ isDiscovering NOTIFY discoveringChanged)
    Q_PROPERTY(int signalStrength READ signalStrength NOTIFY signalStrengthChanged)
    Q_PROPERTY(QString connectionStatus READ connectionStatusText NOTIFY connectionChanged)
    
public:
    explicit DeviceController(QObject* parent = nullptr);
    
    Q_INVOKABLE void startDiscovery();
    Q_INVOKABLE void stopDiscovery();
    Q_INVOKABLE void connectToDevice(const QString& address);
    Q_INVOKABLE void disconnect();
    Q_INVOKABLE QStringList discoveredDevices() const;
    
    bool isConnected() const;
    bool isDiscovering() const;
    int signalStrength() const;
    QString connectionStatusText() const;
    
signals:
    void connectionChanged();
    void discoveringChanged();
    void signalStrengthChanged();
    void deviceDiscovered(const QString& deviceAddress, const QString& deviceName);
    void dartDetected(int value, int multiplier, double confidence);
    void connectionError(const QString& error);
    
private:
    std::unique_ptr<DeviceManager> m_deviceManager;
};

} // namespace Dartomat
