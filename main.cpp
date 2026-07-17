#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
   QQuickStyle::setStyle(QStringLiteral("Basic"));

   QGuiApplication app(argc, argv);
   QQmlApplicationEngine engine;

   // Lädt die QML-Oberfläche
   QUrl const url(QStringLiteral("qrc:/qt/qml/Dartomat/main.qml"));

   engine.load(url);

   if (engine.rootObjects().isEmpty())
      return -1;

   return app.exec();
}