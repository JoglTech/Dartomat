#pragma once

#include <QObject>
#include <memory>
#include "../../storage/Database.hpp"

namespace Dartomat {

class SettingsController : public QObject
{
    Q_OBJECT
    
    Q_PROPERTY(QString defaultGameMode READ defaultGameMode WRITE setDefaultGameMode NOTIFY settingsChanged)
    Q_PROPERTY(int defaultStartingScore READ defaultStartingScore WRITE setDefaultStartingScore NOTIFY settingsChanged)
    Q_PROPERTY(bool soundEnabled READ soundEnabled WRITE setSoundEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool animationsEnabled READ animationsEnabled WRITE setAnimationsEnabled NOTIFY settingsChanged)
    
public:
    explicit SettingsController(QObject* parent = nullptr);
    
    Q_INVOKABLE void loadSettings();
    Q_INVOKABLE void saveSettings();
    
    QString defaultGameMode() const;
    void setDefaultGameMode(const QString& mode);
    int defaultStartingScore() const;
    void setDefaultStartingScore(int score);
    bool soundEnabled() const;
    void setSoundEnabled(bool enabled);
    bool animationsEnabled() const;
    void setAnimationsEnabled(bool enabled);
    
signals:
    void settingsChanged();
    
private:
    std::unique_ptr<Database> m_database;
    QString m_defaultGameMode = "501";
    int m_defaultStartingScore = 501;
    bool m_soundEnabled = true;
    bool m_animationsEnabled = true;
};

} // namespace Dartomat
