#ifndef DARTOMAT_DETECTION_TOOLS_BLEPERIPHERAL_H
#define DARTOMAT_DETECTION_TOOLS_BLEPERIPHERAL_H

#include <memory>
#include <string>

#include <QByteArray>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QObject>
#include <QString>
#include <QTimer>

namespace dartomat::detection {

// A BLE peripheral offering the Nordic UART Service exactly as the app's
// BluetoothManager expects it: the service UUID is advertised (the app
// filters on it), TX notifies device -> app, RX accepts app -> device
// writes. Lines are sent with a trailing '\n' in chunks of kChunkSize bytes,
// which fit the default ATT MTU without negotiation.
//
// Meant to become the BLE part of the Pi service in Phase 6.
class BlePeripheral : public QObject
{
    Q_OBJECT

public:
    static constexpr int kChunkSize = 20;

    explicit BlePeripheral(const QString &advertisedName, QObject *parent = nullptr);
    ~BlePeripheral() override;

    // Sets up the service and starts advertising. After a client
    // disconnects, advertising restarts on its own.
    void start();

    bool isClientSubscribed() const;

    // Sends one protocol line (without the '\n'). Dropped when no client
    // has subscribed to notifications yet.
    bool sendLine(const std::string &line);

signals:
    void advertisingStarted();
    void clientConnected();
    // The client enabled notifications: from now on lines arrive. Sending
    // before this point would be lost, so the handshake goes out here.
    void clientSubscribed();
    void clientDisconnected();
    void lineReceived(const QString &line);
    void errorOccurred(const QString &message);

private:
    void setUpController();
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
    QByteArray mReceiveBuffer;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_TOOLS_BLEPERIPHERAL_H
