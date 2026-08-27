#include "app/controllers/SettingsController.h"

namespace dartomat::app {

SettingsController::SettingsController(QObject *parent)
    : QObject(parent)
{
}

SettingsController::~SettingsController() = default;

} // namespace dartomat::app
