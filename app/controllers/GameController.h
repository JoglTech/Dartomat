#ifndef DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H

#include <QObject>

namespace dartomat::app {

// Placeholder bridging QML to core/game. Behavior will be added once game
// logic is implemented.
class GameController : public QObject
{
    Q_OBJECT

public:
    explicit GameController(QObject *parent = nullptr);
    ~GameController() override;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H
