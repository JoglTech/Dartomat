#include "app/controllers/GameController.h"

namespace dartomat::app {

GameController::GameController(QObject *parent)
    : QObject(parent)
{
}

GameController::~GameController() = default;

} // namespace dartomat::app
