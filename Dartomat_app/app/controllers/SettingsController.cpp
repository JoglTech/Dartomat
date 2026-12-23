#include "app/controllers/SettingsController.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <type_traits>

#include "core/game/Games.h"

namespace dartomat::app {

namespace {

const QString kStartingScore = QStringLiteral("game/defaultStartingScore");
const QString kCheckoutRule = QStringLiteral("game/defaultCheckoutRule");
const QString kLegsToWinSet = QStringLiteral("game/defaultLegsToWinSet");
const QString kSetsToWinMatch = QStringLiteral("game/defaultSetsToWinMatch");
const QString kLastPlayerIds = QStringLiteral("game/lastPlayerIds");
const QString kCheckInRule = QStringLiteral("game/defaultCheckInRule");
const QString kLastGameType = QStringLiteral("game/lastGameType");
const QString kLastGameOptions = QStringLiteral("game/lastGameOptions");
const QString kAutoConnect = QStringLiteral("device/autoConnect");
const QString kBullOff = QStringLiteral("game/bullOff");
const QString kLastDeviceId = QStringLiteral("device/lastDeviceId");
const QString kBoardSimulator = QStringLiteral("device/boardSimulatorEnabled");
const QString kLocalCameraIds = QStringLiteral("device/localCameraIds");
const QString kLocalReplayFolder = QStringLiteral("device/localReplayFolder");
const QString kLocalDetectionEnabled = QStringLiteral("device/localDetection");
const QString kTheme = QStringLiteral("ui/theme");

constexpr int kDefaultStartingScore = 501;
constexpr int kDefaultCheckoutRule = static_cast<int>(core::CheckoutRule::DoubleOut);
constexpr int kDefaultCheckInRule = static_cast<int>(core::CheckInRule::StraightIn);
constexpr int kDefaultLegsToWinSet = 3;
constexpr int kDefaultSetsToWinMatch = 1;
constexpr bool kDefaultAutoConnect = true;
constexpr bool kDefaultBullOff = false;
constexpr int kDefaultTheme = 0; // Theme::System

bool isValidCheckoutRule(int rule)
{
    return rule == static_cast<int>(core::CheckoutRule::StraightOut)
        || rule == static_cast<int>(core::CheckoutRule::DoubleOut)
        || rule == static_cast<int>(core::CheckoutRule::MasterOut);
}

} // namespace

SettingsController *SettingsController::sInstance = nullptr;

// See the constructor comment in the header: if this ever becomes default-
// constructible, QML silently gets its own second instance.
static_assert(!std::is_default_constructible_v<SettingsController>,
              "QML_SINGLETON controllers must not be default-constructible");

SettingsController::SettingsController(QObject *parent)
    : QObject(parent)
    , mSettings()
{
}

SettingsController::SettingsController(const QString &iniFilePath, QObject *parent)
    : QObject(parent)
    , mSettings(iniFilePath, QSettings::IniFormat)
{
}

SettingsController::~SettingsController()
{
    if (sInstance == this) {
        sInstance = nullptr;
    }
}

void SettingsController::setInstance(SettingsController *instance)
{
    sInstance = instance;
}

SettingsController *SettingsController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT_X(sInstance, "SettingsController::create", "setInstance() must be called before QML loads");
    QJSEngine::setObjectOwnership(sInstance, QJSEngine::CppOwnership);
    return sInstance;
}

int SettingsController::getDefaultStartingScore() const
{
    return mSettings.value(kStartingScore, kDefaultStartingScore).toInt();
}

void SettingsController::setDefaultStartingScore(int score)
{
    // 2 is the lowest score any checkout rule can still finish.
    if (score < 2 || score == getDefaultStartingScore()) {
        return;
    }
    mSettings.setValue(kStartingScore, score);
    emit defaultStartingScoreChanged();
}

int SettingsController::getDefaultCheckoutRule() const
{
    const int rule = mSettings.value(kCheckoutRule, kDefaultCheckoutRule).toInt();
    return isValidCheckoutRule(rule) ? rule : kDefaultCheckoutRule;
}

void SettingsController::setDefaultCheckoutRule(int rule)
{
    if (!isValidCheckoutRule(rule) || rule == getDefaultCheckoutRule()) {
        return;
    }
    mSettings.setValue(kCheckoutRule, rule);
    emit defaultCheckoutRuleChanged();
}

int SettingsController::getDefaultLegsToWinSet() const
{
    return mSettings.value(kLegsToWinSet, kDefaultLegsToWinSet).toInt();
}

void SettingsController::setDefaultLegsToWinSet(int legs)
{
    if (legs < 1 || legs == getDefaultLegsToWinSet()) {
        return;
    }
    mSettings.setValue(kLegsToWinSet, legs);
    emit defaultLegsToWinSetChanged();
}

int SettingsController::getDefaultSetsToWinMatch() const
{
    return mSettings.value(kSetsToWinMatch, kDefaultSetsToWinMatch).toInt();
}

void SettingsController::setDefaultSetsToWinMatch(int sets)
{
    if (sets < 1 || sets == getDefaultSetsToWinMatch()) {
        return;
    }
    mSettings.setValue(kSetsToWinMatch, sets);
    emit defaultSetsToWinMatchChanged();
}

int SettingsController::getDefaultCheckInRule() const
{
    const int rule = mSettings.value(kCheckInRule, kDefaultCheckInRule).toInt();
    return rule >= 0 && rule <= static_cast<int>(core::CheckInRule::MasterIn) ? rule : kDefaultCheckInRule;
}

void SettingsController::setDefaultCheckInRule(int rule)
{
    if (rule < 0 || rule > static_cast<int>(core::CheckInRule::MasterIn) || rule == getDefaultCheckInRule()) {
        return;
    }
    mSettings.setValue(kCheckInRule, rule);
    emit defaultCheckInRuleChanged();
}

int SettingsController::getLastGameType() const
{
    const int type = mSettings.value(kLastGameType, 0).toInt();
    return core::isValidGameType(type) ? type : 0;
}

void SettingsController::setLastGameType(int type)
{
    if (!core::isValidGameType(type) || type == getLastGameType()) {
        return;
    }
    mSettings.setValue(kLastGameType, type);
    emit lastGameTypeChanged();
}

QVariantMap SettingsController::getLastGameOptions() const
{
    return mSettings.value(kLastGameOptions).toMap();
}

void SettingsController::setLastGameOptions(const QVariantMap &options)
{
    if (options == getLastGameOptions()) {
        return;
    }
    mSettings.setValue(kLastGameOptions, options);
    emit lastGameOptionsChanged();
}

QVariantList SettingsController::getLastPlayerIds() const
{
    return mSettings.value(kLastPlayerIds).toList();
}

void SettingsController::setLastPlayerIds(const QVariantList &ids)
{
    if (ids == getLastPlayerIds()) {
        return;
    }
    mSettings.setValue(kLastPlayerIds, ids);
    emit lastPlayerIdsChanged();
}

bool SettingsController::getBullOff() const
{
    return mSettings.value(kBullOff, kDefaultBullOff).toBool();
}

void SettingsController::setBullOff(bool enabled)
{
    if (enabled == getBullOff()) {
        return;
    }
    mSettings.setValue(kBullOff, enabled);
    emit bullOffChanged();
}

bool SettingsController::getAutoConnectDevice() const
{
    return mSettings.value(kAutoConnect, kDefaultAutoConnect).toBool();
}

void SettingsController::setAutoConnectDevice(bool enabled)
{
    if (enabled == getAutoConnectDevice()) {
        return;
    }
    mSettings.setValue(kAutoConnect, enabled);
    emit autoConnectDeviceChanged();
}

QString SettingsController::getLastDeviceId() const
{
    return mSettings.value(kLastDeviceId).toString();
}

void SettingsController::setLastDeviceId(const QString &deviceId)
{
    if (deviceId == getLastDeviceId()) {
        return;
    }
    mSettings.setValue(kLastDeviceId, deviceId);
    emit lastDeviceIdChanged();
}

bool SettingsController::getBoardSimulatorEnabled() const
{
    return mSettings.value(kBoardSimulator, false).toBool();
}

void SettingsController::setBoardSimulatorEnabled(bool enabled)
{
    if (enabled == getBoardSimulatorEnabled()) {
        return;
    }
    mSettings.setValue(kBoardSimulator, enabled);
    emit boardSimulatorEnabledChanged();
}

QStringList SettingsController::getLocalCameraIds() const
{
    return mSettings.value(kLocalCameraIds).toStringList();
}

void SettingsController::setLocalCameraIds(const QStringList &ids)
{
    if (ids == getLocalCameraIds()) {
        return;
    }
    mSettings.setValue(kLocalCameraIds, ids);
    emit localCameraIdsChanged();
}

bool SettingsController::getLocalDetectionEnabled() const
{
    return mSettings.value(kLocalDetectionEnabled, false).toBool();
}

void SettingsController::setLocalDetectionEnabled(bool enabled)
{
    if (enabled == getLocalDetectionEnabled()) {
        return;
    }
    mSettings.setValue(kLocalDetectionEnabled, enabled);
    emit localDetectionEnabledChanged();
}

QString SettingsController::getLocalReplayFolder() const
{
    return mSettings.value(kLocalReplayFolder).toString();
}

void SettingsController::setLocalReplayFolder(const QString &folder)
{
    if (folder == getLocalReplayFolder()) {
        return;
    }
    mSettings.setValue(kLocalReplayFolder, folder);
    emit localReplayFolderChanged();
}

SettingsController::Theme SettingsController::getTheme() const
{
    const int theme = mSettings.value(kTheme, kDefaultTheme).toInt();
    if (theme < static_cast<int>(Theme::System) || theme > static_cast<int>(Theme::Dark)) {
        return Theme::System;
    }
    return static_cast<Theme>(theme);
}

void SettingsController::setTheme(Theme theme)
{
    if (theme == getTheme()) {
        return;
    }
    mSettings.setValue(kTheme, static_cast<int>(theme));
    emit themeChanged();
}

void SettingsController::resetToDefaults()
{
    // Remembered state (last players, last device) is not a "setting" the
    // user chose, so a reset leaves it alone.
    setDefaultStartingScore(kDefaultStartingScore);
    setDefaultCheckoutRule(kDefaultCheckoutRule);
    setDefaultCheckInRule(kDefaultCheckInRule);
    setDefaultLegsToWinSet(kDefaultLegsToWinSet);
    setDefaultSetsToWinMatch(kDefaultSetsToWinMatch);
    setAutoConnectDevice(kDefaultAutoConnect);
    setTheme(static_cast<Theme>(kDefaultTheme));
}

} // namespace dartomat::app
