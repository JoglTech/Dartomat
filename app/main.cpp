#include <QGuiApplication>
#include <QQmlApplicationEngine>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("Dartomat");
    app.setOrganizationName("Dartomat");

    QQmlApplicationEngine engine;
    engine.loadFromModule("Dartomat", "Main");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}
