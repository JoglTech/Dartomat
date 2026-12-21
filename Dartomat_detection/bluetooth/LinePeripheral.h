#ifndef DARTOMAT_DETECTION_BLUETOOTH_LINEPERIPHERAL_H
#define DARTOMAT_DETECTION_BLUETOOTH_LINEPERIPHERAL_H

#include <string>

#include <QObject>
#include <QString>

namespace dartomat::detection {

// Something an app can connect to in order to exchange lines of text. One
// app at a time.
class LinePeripheral : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // Becomes visible to apps, and again after each one that disconnects.
    virtual void start() = 0;

    virtual bool isClientSubscribed() const = 0;

    // Sends one protocol line (without the '\n'). Returns false when nobody
    // is listening yet.
    virtual bool sendLine(const std::string &line) = 0;

signals:
    void advertisingStarted();
    void clientConnected();
    // The client enabled notifications: from now on lines arrive. Sending
    // before this point would be lost, so the handshake goes out here.
    void clientSubscribed();
    void clientDisconnected();
    void lineReceived(const QString &line);
    void errorOccurred(const QString &message);
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_BLUETOOTH_LINEPERIPHERAL_H
