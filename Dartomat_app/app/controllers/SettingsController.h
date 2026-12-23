#ifndef DARTOMAT_APP_CONTROLLERS_SETTINGSCONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_SETTINGSCONTROLLER_H

#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

class QQmlEngine;
class QJSEngine;

namespace dartomat::app {

// User-facing app settings, persisted via QSettings (platform-native
// storage -- a plist on macOS). Every setter writes through immediately,
// so there is no separate "save" step.
//
// Exposed to QML as the `SettingsController` singleton. The instance is
// created in main.cpp and handed to the QML engine via create().
class SettingsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Defaults pre-filled when setting up a new game.
    Q_PROPERTY(int defaultStartingScore READ getDefaultStartingScore WRITE setDefaultStartingScore NOTIFY defaultStartingScoreChanged)
    Q_PROPERTY(int defaultCheckoutRule READ getDefaultCheckoutRule WRITE setDefaultCheckoutRule NOTIFY defaultCheckoutRuleChanged)
    Q_PROPERTY(int defaultLegsToWinSet READ getDefaultLegsToWinSet WRITE setDefaultLegsToWinSet NOTIFY defaultLegsToWinSetChanged)
    Q_PROPERTY(int defaultSetsToWinMatch READ getDefaultSetsToWinMatch WRITE setDefaultSetsToWinMatch NOTIFY defaultSetsToWinMatchChanged)

    // Storage player ids selected for the most recent game, so the players
    // page can pre-select the same line-up next time.
    Q_PROPERTY(int defaultCheckInRule READ getDefaultCheckInRule WRITE setDefaultCheckInRule NOTIFY defaultCheckInRuleChanged)
    Q_PROPERTY(QVariantList lastPlayerIds READ getLastPlayerIds WRITE setLastPlayerIds NOTIFY lastPlayerIdsChanged)
    // The game picked last on the new-game page, and the options last used
    // per game ({ "<game type>": { option: value } }).
    Q_PROPERTY(int lastGameType READ getLastGameType WRITE setLastGameType NOTIFY lastGameTypeChanged)
    Q_PROPERTY(QVariantMap lastGameOptions READ getLastGameOptions WRITE setLastGameOptions NOTIFY lastGameOptionsChanged)
    // Decide who starts with a bull-off (two or more players).
    Q_PROPERTY(bool bullOff READ getBullOff WRITE setBullOff NOTIFY bullOffChanged)

    // Device: reconnect to the last used board on app start.
    Q_PROPERTY(bool autoConnectDevice READ getAutoConnectDevice WRITE setAutoConnectDevice NOTIFY autoConnectDeviceChanged)
    Q_PROPERTY(QString lastDeviceId READ getLastDeviceId WRITE setLastDeviceId NOTIFY lastDeviceIdChanged)

    // Developer option: offer the simulated board in the board search.
    Q_PROPERTY(bool boardSimulatorEnabled READ getBoardSimulatorEnabled WRITE setBoardSimulatorEnabled NOTIFY boardSimulatorEnabledChanged)

    // All-in-one mode (DeviceController.localDetectionSupported): the
    // cameras on this computer to use, and a recording to play instead
    // (developer option; empty: use the cameras).
    // The detection with cameras on this computer is offered (Mac, Windows,
    // Linux). Off by default: most use a Dartomat board.
    Q_PROPERTY(bool localDetectionEnabled READ getLocalDetectionEnabled WRITE setLocalDetectionEnabled NOTIFY localDetectionEnabledChanged)
    Q_PROPERTY(QStringList localCameraIds READ getLocalCameraIds WRITE setLocalCameraIds NOTIFY localCameraIdsChanged)
    Q_PROPERTY(QString localReplayFolder READ getLocalReplayFolder WRITE setLocalReplayFolder NOTIFY localReplayFolderChanged)

    Q_PROPERTY(Theme theme READ getTheme WRITE setTheme NOTIFY themeChanged)

public:
    enum class Theme
    {
        System,
        Light,
        Dark
    };
    Q_ENUM(Theme)

    // Uses the app's organization/application name (set in main.cpp).
    // Tests pass an explicit .ini path instead, so they never touch the
    // real user settings.
    //
    // Deliberately no default argument: a default-constructible
    // QML_SINGLETON is instantiated by the QML engine itself, ignoring
    // create(), which would leave QML with a second, separate instance.
    explicit SettingsController(QObject *parent);
    SettingsController(const QString &iniFilePath, QObject *parent);
    ~SettingsController() override;

    static void setInstance(SettingsController *instance);
    static SettingsController *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    int getDefaultStartingScore() const;
    void setDefaultStartingScore(int score);

    int getDefaultCheckoutRule() const;
    void setDefaultCheckoutRule(int rule);

    int getDefaultLegsToWinSet() const;
    void setDefaultLegsToWinSet(int legs);

    int getDefaultSetsToWinMatch() const;
    void setDefaultSetsToWinMatch(int sets);

    int getDefaultCheckInRule() const;
    void setDefaultCheckInRule(int rule);

    QVariantList getLastPlayerIds() const;
    void setLastPlayerIds(const QVariantList &ids);

    int getLastGameType() const;
    void setLastGameType(int type);

    QVariantMap getLastGameOptions() const;
    void setLastGameOptions(const QVariantMap &options);

    bool getBullOff() const;
    void setBullOff(bool enabled);
    bool getAutoConnectDevice() const;
    void setAutoConnectDevice(bool enabled);

    QString getLastDeviceId() const;
    void setLastDeviceId(const QString &deviceId);

    bool getBoardSimulatorEnabled() const;
    void setBoardSimulatorEnabled(bool enabled);

    bool getLocalDetectionEnabled() const;
    void setLocalDetectionEnabled(bool enabled);
    QStringList getLocalCameraIds() const;
    void setLocalCameraIds(const QStringList &ids);

    QString getLocalReplayFolder() const;
    void setLocalReplayFolder(const QString &folder);

    Theme getTheme() const;
    void setTheme(Theme theme);

    Q_INVOKABLE void resetToDefaults();

signals:
    void defaultStartingScoreChanged();
    void defaultCheckoutRuleChanged();
    void defaultLegsToWinSetChanged();
    void defaultSetsToWinMatchChanged();
    void lastPlayerIdsChanged();
    void defaultCheckInRuleChanged();
    void lastGameTypeChanged();
    void lastGameOptionsChanged();
    void autoConnectDeviceChanged();
    void bullOffChanged();
    void lastDeviceIdChanged();
    void boardSimulatorEnabledChanged();
    void localDetectionEnabledChanged();
    void localCameraIdsChanged();
    void localReplayFolderChanged();
    void themeChanged();

private:
    QSettings mSettings;

    static SettingsController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_SETTINGSCONTROLLER_H
