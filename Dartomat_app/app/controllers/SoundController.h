#ifndef DARTOMAT_APP_CONTROLLERS_SOUNDCONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_SOUNDCONTROLLER_H

#include <QHash>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

class QQmlEngine;
class QJSEngine;
class QSoundEffect;
class QTextToSpeech;

namespace dartomat::app {

class GameController;

// Sound effects and an English caller during a game: a sound for every
// dart, the bust, a checkout, the takeout; the caller calls each dart, the
// turn's score ("One hundred and eighty!"), "you require" and "Game shot".
// Follows the GameController's signals. Sound effects need Qt Multimedia,
// the caller Qt TextToSpeech and a voice of the system; without them the
// app works silently. The settings are kept with QSettings.
//
// Exposed to QML as the `SoundController` singleton.
class SoundController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // What this build and system can do.
    Q_PROPERTY(bool effectsAvailable READ isEffectsAvailable CONSTANT)
    Q_PROPERTY(bool speechAvailable READ isSpeechAvailable NOTIFY speechAvailableChanged)

    Q_PROPERTY(bool effectsEnabled READ isEffectsEnabled WRITE setEffectsEnabled NOTIFY settingsChanged)
    // The caller calls every dart ("Treble twenty").
    Q_PROPERTY(bool callDarts READ getCallDarts WRITE setCallDarts NOTIFY settingsChanged)
    // The caller calls scores: an X01 turn's score, "you require", "Game shot".
    Q_PROPERTY(bool callScores READ getCallScores WRITE setCallScores NOTIFY settingsChanged)
    // 0-1, for effects and the caller.
    Q_PROPERTY(double volume READ getVolume WRITE setVolume NOTIFY settingsChanged)

public:
    SoundController(GameController *game, QObject *parent = nullptr);
    ~SoundController() override;

    static void setInstance(SoundController *instance);
    static SoundController *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    bool isEffectsAvailable() const;
    bool isSpeechAvailable() const;
    bool isEffectsEnabled() const;
    void setEffectsEnabled(bool enabled);
    bool getCallDarts() const;
    void setCallDarts(bool enabled);
    bool getCallScores() const;
    void setCallScores(bool enabled);
    double getVolume() const;
    void setVolume(double volume);

    // A sample, for the settings: a dart sound and "Treble twenty".
    Q_INVOKABLE void test();

signals:
    void settingsChanged();
    void speechAvailableChanged();
    // What is played and called, also when this build or system can't
    // (for the tests).
    void played(const QString &name);
    void spoken(const QString &text);

private:
    void onGameStarted();
    void onDartThrown(int playerIndex, int sector, int ring);
    void onBust();
    void onLegWon(int playerIndex, const char *ending);
    void onTurnPassed(int playerIndex);

    void chooseVoice();
    void play(const QString &name);
    void say(const QString &text);
    void stopSpeaking();
    QString playerName(int playerIndex) const;

    GameController *mGame;
    QSettings mSettings;
    QHash<QString, QSoundEffect *> mEffects;
    QTextToSpeech *mSpeech;

    static SoundController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_SOUNDCONTROLLER_H
