#include "SettingsController.hpp"

namespace Dartomat {

SettingsController::SettingsController(QObject* parent)
    : QObject(parent)
    , m_database(std::make_unique<Database>())
{
}

void SettingsController::loadSettings()
{
    emit settingsChanged();
}

void SettingsController::saveSettings()
{
}

QString SettingsController::defaultGameMode() const
{
    return m_defaultGameMode;
}

void SettingsController::setDefaultGameMode(const QString& mode)
{
    if (m_defaultGameMode != mode) {
        m_defaultGameMode = mode;
        emit settingsChanged();
    }
}

int SettingsController::defaultStartingScore() const
{
    return m_defaultStartingScore;
}

void SettingsController::setDefaultStartingScore(int score)
{
    if (m_defaultStartingScore != score) {
        m_defaultStartingScore = score;
        emit settingsChanged();
    }
}

bool SettingsController::soundEnabled() const
{
    return m_soundEnabled;
}

void SettingsController::setSoundEnabled(bool enabled)
{
    if (m_soundEnabled != enabled) {
        m_soundEnabled = enabled;
        emit settingsChanged();
    }
}

bool SettingsController::animationsEnabled() const
{
    return m_animationsEnabled;
}

void SettingsController::setAnimationsEnabled(bool enabled)
{
    if (m_animationsEnabled != enabled) {
        m_animationsEnabled = enabled;
        emit settingsChanged();
    }
}

} // namespace Dartomat
