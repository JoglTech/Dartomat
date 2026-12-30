#ifndef DARTOMAT_APP_CONTROLLERS_DIAGNOSTICSCONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_DIAGNOSTICSCONTROLLER_H

#include <functional>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

class QQmlEngine;
class QJSEngine;
class QThread;

namespace dartomat::app {

// Packs what helps to find detection problems into one ZIP file, so it can
// be sent on without a terminal: the camera detection's log and the
// pictures of darts it didn't recognize (both kept by the detection in the
// app's data folder), plus a short description of the app, the system and
// the board. Players, games and statistics aren't included. The ZIP goes to
// the Downloads folder (the data folder if there is none) and is written in
// the background.
//
// Exposed to QML as the `DiagnosticsController` singleton.
class DiagnosticsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
    // Pictures of darts the detection didn't recognize, as of refresh().
    Q_PROPERTY(int unclearCount READ getUnclearCount NOTIFY dataChanged)
    // Whether the camera detection ran on this computer (it left a log).
    Q_PROPERTY(bool hasDetectionLog READ hasDetectionLog NOTIFY dataChanged)
    // The last ZIP written, and its folder (to open it).
    Q_PROPERTY(QString lastExport READ getLastExport NOTIFY exportFinished)
    Q_PROPERTY(QUrl lastExportFolder READ getLastExportFolder NOTIFY exportFinished)

public:
    explicit DiagnosticsController(const QString &dataFolder, QObject *parent = nullptr);
    ~DiagnosticsController() override;

    static void setInstance(DiagnosticsController *instance);
    static DiagnosticsController *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    // Lines about the app, the system and the board for info.txt; asked
    // when an export starts.
    void setInfoProvider(std::function<QString()> provider);
    // Where the ZIP goes; by default the Downloads folder.
    void setExportFolder(const QString &folder);

    bool isBusy() const;
    int getUnclearCount() const;
    bool hasDetectionLog() const;
    QString getLastExport() const;
    QUrl getLastExportFolder() const;

    // Looks again at what there is to export.
    Q_INVOKABLE void refresh();
    // Starts writing the ZIP; false if an export is still running.
    // exportFinished() follows with its path or exportFailed().
    Q_INVOKABLE bool exportDiagnostics();

signals:
    void busyChanged();
    void dataChanged();
    void exportFinished(const QString &path);
    void exportFailed(const QString &message);

private:
    QString exportFolder() const;

    QString mDataFolder;
    QString mExportFolder;
    std::function<QString()> mInfoProvider;
    QPointer<QThread> mThread;
    int mUnclearCount = 0;
    bool mHasDetectionLog = false;
    QString mLastExport;

    static DiagnosticsController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_DIAGNOSTICSCONTROLLER_H
