#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQmlContext>

#include "controllers/GameController.hpp"
#include "controllers/DeviceController.hpp"
#include "controllers/StatisticsController.hpp"
#include "controllers/SettingsController.hpp"

int main(int argc, char *argv[])
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setApplicationName("Dartomat");
    app.setOrganizationName("Dartomat");

    QQmlApplicationEngine engine;

    Dartomat::GameController gameController;
    Dartomat::DeviceController deviceController;
    Dartomat::StatisticsController statisticsController;
    Dartomat::SettingsController settingsController;

    engine.rootContext()->setContextProperty("gameController", &gameController);
    engine.rootContext()->setContextProperty("deviceController", &deviceController);
    engine.rootContext()->setContextProperty("statisticsController", &statisticsController);
    engine.rootContext()->setContextProperty("settingsController", &settingsController);

    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Dartomat/qml/Main.qml")));

    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
