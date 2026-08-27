#ifndef DARTOMAT_APP_CONTROLLERS_STATISTICSCONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_STATISTICSCONTROLLER_H

#include <QObject>

namespace dartomat::app {

// Placeholder bridging QML to storage/statistics. Behavior will be added
// once statistics logic is implemented.
class StatisticsController : public QObject
{
    Q_OBJECT

public:
    explicit StatisticsController(QObject *parent = nullptr);
    ~StatisticsController() override;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_STATISTICSCONTROLLER_H
