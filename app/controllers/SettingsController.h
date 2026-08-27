#ifndef DARTOMAT_APP_CONTROLLERS_SETTINGSCONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_SETTINGSCONTROLLER_H

#include <QObject>

namespace dartomat::app {

// Placeholder bridging QML to app settings. Behavior will be added once
// settings logic is implemented.
class SettingsController : public QObject
{
    Q_OBJECT

public:
    explicit SettingsController(QObject *parent = nullptr);
    ~SettingsController() override;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_SETTINGSCONTROLLER_H
