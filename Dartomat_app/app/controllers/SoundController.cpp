#include "SoundController.h"

#include <algorithm>
#include <utility>

#include <QLocale>
#include <QQmlEngine>
#include <QUrl>

#ifdef DARTOMAT_HAS_SOUND_EFFECTS
#include <QSoundEffect>
#endif
#ifdef DARTOMAT_HAS_SPEECH
#include <QTextToSpeech>
#endif

#include "GameController.h"
#include "core/caller/Caller.h"

namespace dartomat::app {

SoundController *SoundController::sInstance = nullptr;

namespace {

const char *const kEffectsKey = "sound/effects";
const char *const kCallDartsKey = "sound/callDarts";
const char *const kCallScoresKey = "sound/callScores";
const char *const kVolumeKey = "sound/volume";

const char *const kEffectNames[] = { "hit", "miss", "bust", "checkout", "maximum", "win", "takeout" };

} // namespace

SoundController::SoundController(GameController *game, QObject *parent)
    : QObject(parent)
    , mGame(game)
    , mSpeech(nullptr)
{
#ifdef DARTOMAT_HAS_SOUND_EFFECTS
    for (const char *name : kEffectNames) {
        auto *effect = new QSoundEffect(this);
        effect->setSource(QUrl(QStringLiteral("qrc:/sounds/%1.wav").arg(QLatin1String(name))));
        mEffects.insert(QLatin1String(name), effect);
    }
#endif
#ifdef DARTOMAT_HAS_SPEECH
    // The real engine of the system; Qt's "mock" engine (shipped with some
    // Qt installs) only pretends to speak.
    QStringList engines = QTextToSpeech::availableEngines();
    engines.removeAll(QStringLiteral("mock"));
    if (!engines.isEmpty()) {
        mSpeech = new QTextToSpeech(engines.first(), this);
        // Some engines only know their voices once they are ready.
        chooseVoice();
        connect(mSpeech, &QTextToSpeech::stateChanged, this, [this](QTextToSpeech::State state) {
            if (state == QTextToSpeech::Ready) {
                chooseVoice();
            }
            emit speechAvailableChanged();
        });
    }
#endif
    setVolume(getVolume()); // passes it on

    if (mGame) {
        connect(mGame, &GameController::gameStarted, this, [this] { onGameStarted(); });
        connect(mGame, &GameController::dartThrown, this,
                [this](int playerIndex, int sector, int ring, int) { onDartThrown(playerIndex, sector, ring); });
        connect(mGame, &GameController::bust, this, [this] { onBust(); });
        connect(mGame, &GameController::legWon, this, [this](int index) { onLegWon(index, ""); });
        connect(mGame, &GameController::setWon, this, [this](int index) { onLegWon(index, ", and the set"); });
        connect(mGame, &GameController::matchWon, this, [this](int index) { onLegWon(index, ", and the match"); });
        connect(mGame, &GameController::turnPassed, this, &SoundController::onTurnPassed);
    }
}

SoundController::~SoundController()
{
    if (sInstance == this) {
        sInstance = nullptr;
    }
}

void SoundController::setInstance(SoundController *instance)
{
    sInstance = instance;
}

SoundController *SoundController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT(sInstance);
    QJSEngine::setObjectOwnership(sInstance, QJSEngine::CppOwnership);
    return sInstance;
}

bool SoundController::isEffectsAvailable() const
{
    return !mEffects.isEmpty();
}

bool SoundController::isSpeechAvailable() const
{
#ifdef DARTOMAT_HAS_SPEECH
    return mSpeech && mSpeech->state() != QTextToSpeech::Error;
#else
    return false;
#endif
}

void SoundController::chooseVoice()
{
#ifdef DARTOMAT_HAS_SPEECH
    if (!mSpeech || mSpeech->locale().language() == QLocale::English) {
        return;
    }
    // An English voice, a British one if there is (as in darts).
    QLocale chosen;
    bool found = false;
    for (const QLocale &locale : mSpeech->availableLocales()) {
        if (locale.language() != QLocale::English) {
            continue;
        }
        if (!found || locale.territory() == QLocale::UnitedKingdom) {
            chosen = locale;
            found = true;
        }
    }
    if (found) {
        mSpeech->setLocale(chosen);
    }
#endif
}

bool SoundController::isEffectsEnabled() const
{
    return mSettings.value(kEffectsKey, true).toBool();
}

void SoundController::setEffectsEnabled(bool enabled)
{
    if (enabled != isEffectsEnabled()) {
        mSettings.setValue(kEffectsKey, enabled);
        emit settingsChanged();
    }
}

bool SoundController::getCallDarts() const
{
    return mSettings.value(kCallDartsKey, true).toBool();
}

void SoundController::setCallDarts(bool enabled)
{
    if (enabled != getCallDarts()) {
        mSettings.setValue(kCallDartsKey, enabled);
        if (!enabled && !getCallScores()) {
            stopSpeaking();
        }
        emit settingsChanged();
    }
}

bool SoundController::getCallScores() const
{
    return mSettings.value(kCallScoresKey, true).toBool();
}

void SoundController::setCallScores(bool enabled)
{
    if (enabled != getCallScores()) {
        mSettings.setValue(kCallScoresKey, enabled);
        if (!enabled && !getCallDarts()) {
            stopSpeaking();
        }
        emit settingsChanged();
    }
}

double SoundController::getVolume() const
{
    return std::clamp(mSettings.value(kVolumeKey, 0.8).toDouble(), 0.0, 1.0);
}

void SoundController::setVolume(double volume)
{
    volume = std::clamp(volume, 0.0, 1.0);
#ifdef DARTOMAT_HAS_SOUND_EFFECTS
    for (QSoundEffect *effect : std::as_const(mEffects)) {
        effect->setVolume(static_cast<float>(volume));
    }
#endif
#ifdef DARTOMAT_HAS_SPEECH
    if (mSpeech) {
        mSpeech->setVolume(volume);
    }
#endif
    if (!qFuzzyCompare(1.0 + volume, 1.0 + getVolume())) {
        mSettings.setValue(kVolumeKey, volume);
        emit settingsChanged();
    }
}

void SoundController::test()
{
    play(QStringLiteral("hit"));
    stopSpeaking();
    say(QString::fromStdString(core::callDart(core::Dart(20, core::Ring::Treble))));
}

void SoundController::onGameStarted()
{
    stopSpeaking();
    if (getCallScores()) {
        say(QStringLiteral("Game on!"));
    }
}

void SoundController::onDartThrown(int playerIndex, int sector, int ring)
{
    Q_UNUSED(playerIndex)
    const core::Dart dart(sector, static_cast<core::Ring>(ring));
    play(dart.getRing() == core::Ring::Miss ? QStringLiteral("miss") : QStringLiteral("hit"));
    if (getCallDarts()) {
        say(QString::fromStdString(core::callDart(dart)));
    }

    const QString note = mGame->getTurnNote();
    if (note == QLatin1String("CHECKOUT")) { // 121 Checkout: a try made
        play(QStringLiteral("checkout"));
        if (getCallScores()) {
            say(QStringLiteral("Checkout!"));
        }
    } else if (note == QLatin1String("SHANGHAI!")) {
        if (getCallScores()) {
            say(QStringLiteral("Shanghai!"));
        }
    } else if (note == QLatin1String("HALVED") || note == QLatin1String("OUT") || note == QLatin1String("MISSED")) {
        play(QStringLiteral("bust"));
    }

    // The score of a complete X01 turn, as the caller calls it.
    if (mGame->getGameType() == GameController::GameType::X01 && mGame->isTurnComplete() && !mGame->isTurnBust()
        && mGame->getState() == GameController::GameState::InProgress) {
        const int points = mGame->getTurnScore();
        if (points == 180) {
            play(QStringLiteral("maximum"));
        }
        if (getCallScores()) {
            say(QString::fromStdString(core::callTurnScore(points)));
        }
    }
}

void SoundController::onBust()
{
    play(QStringLiteral("bust"));
    if (getCallScores()) {
        say(QStringLiteral("Bust"));
    }
}

void SoundController::onLegWon(int playerIndex, const char *ending)
{
    const bool match = QLatin1String(ending).contains(QLatin1String("match"));
    play(match ? QStringLiteral("win") : QStringLiteral("checkout"));
    if (!getCallScores()) {
        return;
    }
    // "Game shot" is said when an X01 leg is checked out; other games just
    // say who won.
    if (mGame->getGameType() == GameController::GameType::X01) {
        say(QStringLiteral("Game shot") + QLatin1String(ending) + QLatin1Char('!'));
    } else {
        const QString name = playerName(playerIndex);
        say(match ? name + QStringLiteral(" wins the match!") : name + QStringLiteral(" wins the leg!"));
    }
}

void SoundController::onTurnPassed(int playerIndex)
{
    play(QStringLiteral("takeout"));
    if (!getCallScores() || mGame->getGameType() != GameController::GameType::X01) {
        return;
    }
    const QVariantList players = mGame->getPlayers();
    if (playerIndex < 0 || playerIndex >= players.size()) {
        return;
    }
    const int score = players[playerIndex].toMap().value(QStringLiteral("score")).toInt();
    const auto rule = static_cast<core::CheckoutRule>(static_cast<int>(mGame->getCheckoutRule()));
    if (core::callsRequire(score, rule)) {
        say(QString::fromStdString(core::callRequire(playerName(playerIndex).toStdString(), score)));
    }
}

void SoundController::play(const QString &name)
{
    if (!isEffectsEnabled()) {
        return;
    }
    emit played(name);
#ifdef DARTOMAT_HAS_SOUND_EFFECTS
    if (QSoundEffect *effect = mEffects.value(name)) {
        effect->play();
    }
#endif
}

void SoundController::say(const QString &text)
{
    emit spoken(text);
#ifdef DARTOMAT_HAS_SPEECH
    if (mSpeech) {
        mSpeech->enqueue(text);
    }
#endif
}

void SoundController::stopSpeaking()
{
#ifdef DARTOMAT_HAS_SPEECH
    if (mSpeech) {
        mSpeech->stop(QTextToSpeech::BoundaryHint::Immediate);
    }
#endif
}

QString SoundController::playerName(int playerIndex) const
{
    const QVariantList players = mGame->getPlayers();
    if (playerIndex < 0 || playerIndex >= players.size()) {
        return {};
    }
    return players[playerIndex].toMap().value(QStringLiteral("name")).toString();
}

} // namespace dartomat::app
