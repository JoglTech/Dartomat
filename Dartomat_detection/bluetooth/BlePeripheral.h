#ifndef DARTOMAT_DETECTION_BLUETOOTH_BLEPERIPHERAL_H
#define DARTOMAT_DETECTION_BLUETOOTH_BLEPERIPHERAL_H

#include <memory>
#include <string>

#include <QByteArray>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QString>
#include <QTimer>

#include "bluetooth/LinePeripheral.h"

namespace dartomat::detection {

// A BLE peripheral offering the Nordic UART Service exactly as the app's
// BluetoothManager expects it: the service UUID is advertised (the app
// filters on it), TX notifies device -> app, RX accepts app -> device
// writes. Lines are sent with a trailing '\n' in chunks of kChunkSize bytes,
// which fit the default ATT MTU without negotiation.
//
// If Bluetooth isn't available (yet), it keeps trying.
class BlePeripheral : public LinePeripheral
{
    Q_OBJECT

public:
    static constexpr int kChunkSize = 20;

    explicit BlePeripheral(const QString &advertisedName, QObject *parent = nullptr);
    ~BlePeripheral() override;

    void start() override;
    bool isClientSubscribed() const override;
    bool sendLine(const std::string &line) override;

private:
    void setUpController();
    void onError(const QString &message);
    void onConnected();
    void onDisconnected();
    void onDescriptorWritten(const QLowEnergyDescriptor &descriptor, const QByteArray &value);
    void onCharacteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &value);
    void markSubscribed();

    QString mAdvertisedName;
    std::unique_ptr<QLowEnergyController> mController;
    std::unique_ptr<QLowEnergyService> mService;
    bool mClientConnected;
    bool mSubscribed;
    // Some backends don't report the client's notification subscription;
    // after this delay a connected client counts as subscribed anyway.
    QTimer mSubscribeFallbackTimer;
    QTimer mRetryTimer;
    QByteArray mReceiveBuffer;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_BLUETOOTH_BLEPERIPHERAL_H
