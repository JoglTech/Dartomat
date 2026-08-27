#include "app/controllers/DeviceController.h"

namespace dartomat::app {

DeviceController::DeviceController(QObject *parent)
    : QObject(parent)
{
}

DeviceController::~DeviceController() = default;

} // namespace dartomat::app
