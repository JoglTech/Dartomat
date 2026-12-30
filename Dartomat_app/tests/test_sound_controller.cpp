// Unit tests for app/controllers/SoundController: which sounds are played
// and what the caller says while a game is played through the real
// GameController. Built without Qt Multimedia and TextToSpeech, so nothing
// is heard; the controller reports what it would play and say.
// Plain executable, registered with CTest -- no external test framework.

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QStringList>
#include <QTemporaryDir>
#include <iostream>
#include <string>

#include "app/controllers/GameController.h"
#include "app/controllers/SoundController.h"
#include "storage/Database.h"

using namespace dartomat;
using app::GameController;
using app::SoundController;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

constexpr int kSingle = static_cast<int>(GameController::Ring::Single);
constexpr int kDouble = static_cast<int>(GameController::Ring::Double);
constexpr int kTreble = static_cast<int>(GameController::Ring::Treble);
constexpr int kDoubleOut = static_cast<int>(GameController::CheckoutRule::DoubleOut);

struct Fixture
{
    storage::Database db;
    int alice = -1;
    int bob = -1;
    GameController game { &db };
    SoundController sound { &game };
    QStringList played;
    QStringList spoken;

    Fixture()
    {
        QSettings().clear();
        db.open(":memory:");
        alice = db.addPlayer("Alice");
        bob = db.addPlayer("Bob");
        QObject::connect(&sound, &SoundController::played, [this](const QString &name) { played << name; });
        QObject::connect(&sound, &SoundController::spoken, [this](const QString &text) { spoken << text; });
    }

    void clear()
    {
        played.clear();
        spoken.clear();
    }

    std::string said() const { return spoken.join(" | ").toStdString(); }
};

void testMaximum()
{
    Fixture f;
    f.game.startGame({ f.alice, f.bob }, 501, kDoubleOut, 1, 1);
    expect(f.spoken == QStringList { "Game on!" }, "the game starts with \"Game on!\": " + f.said());
    f.clear();

    f.game.recordHit(20, kTreble);
    f.game.recordHit(20, kTreble);
    expect(f.spoken == QStringList({ "Treble twenty", "Treble twenty" }), "every dart is called: " + f.said());
    expect(f.played == QStringList({ "hit", "hit" }), "every dart has a sound");
    f.game.recordHit(20, kTreble);
    expect(f.spoken.size() == 4 && f.spoken[3] == "One hundred and eighty!", "the turn is called: " + f.said());
    expect(f.played.contains("maximum"), "180 has its own sound");

    f.clear();
    f.game.nextTurn();
    expect(f.played == QStringList { "takeout" }, "the takeout has a sound");
    expect(f.spoken.isEmpty(), "501 isn't a finish, nothing is required: " + f.said());
}

void testRequireAndMisses()
{
    Fixture f;
    f.game.startGame({ f.alice, f.bob }, 100, kDoubleOut, 1, 1);
    f.clear();

    f.game.recordHit(20, kSingle);
    f.game.nextTurn(); // two misses filled in
    expect(f.spoken.size() == 2 && f.spoken[0] == "Twenty" && f.spoken[1] == "Bob, you require one hundred",
           "filled misses aren't called, the next player's finish is: " + f.said());
    expect(f.played == QStringList({ "hit", "takeout" }), "filled misses have no sound");

    f.clear();
    f.game.recordHit(0, static_cast<int>(GameController::Ring::Miss));
    expect(f.spoken == QStringList { "Miss" } && f.played == QStringList { "miss" }, "a miss is called: " + f.said());
}

void testBust()
{
    Fixture f;
    f.game.startGame({ f.alice, f.bob }, 40, kDoubleOut, 1, 1);
    f.clear();

    f.game.recordHit(20, kSingle);
    f.game.recordHit(19, kSingle);
    expect(f.spoken.endsWith("Bust") && !f.spoken.join(' ').contains("No score"),
           "a bust is called as such, not as a score: " + f.said());
    expect(f.played.endsWith("bust"), "a bust has its sound");
}

void testGameShot()
{
    Fixture f;
    f.game.startGame({ f.alice, f.bob }, 40, kDoubleOut, 1, 1);
    f.clear();

    f.game.recordHit(20, kDouble);
    expect(f.spoken == QStringList({ "Double twenty", "Game shot, and the match!" }),
           "the winning dart and \"Game shot\": " + f.said());
    expect(f.played.endsWith("win"), "the match win has its sound");

    Fixture legs;
    legs.game.startGame({ legs.alice, legs.bob }, 40, kDoubleOut, 2, 1);
    legs.clear();
    legs.game.recordHit(20, kDouble);
    expect(legs.spoken.endsWith("Game shot!"), "a leg: \"Game shot!\": " + legs.said());
    expect(legs.played.endsWith("checkout"), "a leg checkout has its sound");
}

void testOtherGames()
{
    Fixture f;
    const int checkout121 = static_cast<int>(GameController::GameType::Checkout121);
    expect(f.game.startMatch({ f.alice }, checkout121, {}), "121 Checkout starts");
    f.clear();
    f.game.recordHit(20, kTreble); // 61
    f.game.recordHit(19, kTreble); // 4
    f.game.recordHit(2, kDouble); // out
    expect(f.spoken.endsWith("Checkout!"), "121 Checkout calls a checkout: " + f.said());
    expect(f.played.endsWith("checkout"), "with its sound");
    expect(!f.spoken.join(' ').contains("Sixty"), "no X01 turn score in a training game: " + f.said());
}

void testSettings()
{
    Fixture f;
    f.sound.setCallDarts(false);
    f.sound.setEffectsEnabled(false);
    f.game.startGame({ f.alice, f.bob }, 501, kDoubleOut, 1, 1);
    f.clear();
    for (int i = 0; i < 3; ++i) {
        f.game.recordHit(20, kTreble);
    }
    expect(f.played.isEmpty(), "no sounds when effects are off");
    expect(f.spoken == QStringList { "One hundred and eighty!" }, "scores are still called: " + f.said());

    f.sound.setCallScores(false);
    f.clear();
    f.game.nextTurn();
    f.game.recordHit(20, kTreble);
    expect(f.spoken.isEmpty(), "nothing is said with both off: " + f.said());

    f.sound.setVolume(3);
    expect(f.sound.getVolume() == 1.0, "the volume is kept within 0-1");
    expect(SoundController(&f.game).getCallDarts() == false, "the settings are kept");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    // The settings go to a temporary folder, not the user's.
    QTemporaryDir settingsDir;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());
    QCoreApplication::setOrganizationName("DartomatTest");
    QCoreApplication::setApplicationName("test_sound_controller");

    testMaximum();
    testRequireAndMisses();
    testBust();
    testGameShot();
    testOtherGames();
    testSettings();

    if (gFailures == 0) {
        std::cout << "All sound controller tests passed\n";
        return 0;
    }
    std::cerr << gFailures << " failure(s)\n";
    return 1;
}
