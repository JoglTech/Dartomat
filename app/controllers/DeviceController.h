#ifndef DARTOMAT_APP_CONTROLLERS_DEVICECONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_DEVICECONTROLLER_H

#include <QObject>

namespace dartomat::app {

// Placeholder bridging QML to device/. Behavior will be added once device
// logic is implemented.
class DeviceController : public QObject
{
    Q_OBJECT

public:
    explicit DeviceController(QObject *parent = nullptr);
    ~DeviceController() override;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_DEVICECONTROLLER_H
