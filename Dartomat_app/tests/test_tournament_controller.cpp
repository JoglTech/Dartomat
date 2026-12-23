// Tests for TournamentController together with the real GameController:
// creating tournaments, playing their matches as normal games, taking the
// results over when the game is saved, other games in between, and loading
// a tournament again from the database.
//
// Uses an in-memory Database; needs a QCoreApplication for Qt's SQLite
// driver.

#include <QCoreApplication>
#include <QSignalSpy>
#include <QVariantList>
#include <QVariantMap>
#include <iostream>
#include <string>

#include "app/controllers/GameController.h"
#include "app/controllers/TournamentController.h"
#include "storage/Database.h"

using namespace dartomat;
using app::GameController;
using app::TournamentController;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

// 101, double out, one leg: T20, 1, D20 finishes in one turn.
QVariantMap quickX01()
{
    return QVariantMap {
        { QStringLiteral("startingScore"), 101 },
        { QStringLiteral("checkoutRule"), static_cast<int>(GameController::CheckoutRule::DoubleOut) },
        { QStringLiteral("legsToWinSet"), 1 },
        { QStringLiteral("setsToWinMatch"), 1 },
    };
}

QString currentName(GameController &game)
{
    return game.getPlayers()[game.getCurrentPlayerIndex()].toMap().value(QStringLiteral("name")).toString();
}

// Plays the running match until `winner` has won it, then saves it.
void winMatch(GameController &game, const QString &winner)
{
    for (int guard = 0; guard < 50 && game.getState() == GameController::GameState::InProgress; ++guard) {
        if (currentName(game) == winner) {
            game.recordHit(20, static_cast<int>(GameController::Ring::Treble));
            game.recordHit(1, static_cast<int>(GameController::Ring::Single));
            game.recordHit(20, static_cast<int>(GameController::Ring::Double));
        } else {
            game.nextTurn(); // three misses
        }
    }
    expect(game.getState() == GameController::GameState::MatchFinished, "the match is won by " + winner.toStdString());
    expect(game.confirmMatchResult(), "and saved");
}

QVariantList ids(const std::initializer_list<int> &values)
{
    QVariantList list;
    for (const int value : values) {
        list.append(value);
    }
    return list;
}

void testKnockoutThroughGames()
{
    storage::Database db;
    db.open(":memory:");
    const int ann = db.addPlayer("Ann");
    const int ben = db.addPlayer("Ben");
    const int cat = db.addPlayer("Cat");
    const int dan = db.addPlayer("Dan");

    GameController game(&db);
    TournamentController tournaments(&db, &game);
    QSignalSpy won(&tournaments, &TournamentController::tournamentWon);

    const int id = tournaments.createTournament(QStringLiteral("Cup"), static_cast<int>(TournamentController::Format::Knockout),
                                                ids({ ann, ben, cat, dan }),
                                                static_cast<int>(GameController::GameType::X01), quickX01(), 0, 0, false);
    expect(id > 0, "knockout created");
    QVariantMap current = tournaments.getCurrent();
    expect(current.value(QStringLiteral("name")).toString() == "Cup", "and opened");
    expect(current.value(QStringLiteral("rounds")).toList().size() == 2, "semi-finals and final");
    expect(current.value(QStringLiteral("nextMatches")).toList().size() == 2, "two semi-finals to play");
    expect(current.value(QStringLiteral("total")).toInt() == 3, "3 matches in all");

    // Semi-final 1: Ann (seed 1) v Dan (seed 4); Dan wins.
    const QVariantMap semi = current.value(QStringLiteral("nextMatches")).toList()[0].toMap();
    expect(semi.value(QStringLiteral("nameA")).toString() == "Ann" && semi.value(QStringLiteral("nameB")).toString() == "Dan",
           "seed 1 v seed 4");
    expect(tournaments.playMatch(semi.value(QStringLiteral("number")).toInt(), false), "semi-final started");
    expect(tournaments.isPlayingMatch(), "a tournament match is running");
    expect(tournaments.getActiveMatchTitle() == "Cup · Semi-finals", "its title");
    expect(game.getPlayers().size() == 2, "two players in the game");
    winMatch(game, QStringLiteral("Dan"));

    current = tournaments.getCurrent();
    const QVariantMap played = current.value(QStringLiteral("rounds")).toList()[0].toMap()
                                   .value(QStringLiteral("matches")).toList()[0].toMap();
    expect(played.value(QStringLiteral("done")).toBool() && played.value(QStringLiteral("winnerSide")).toInt() == 1,
           "Dan's win is taken over");
    expect(played.value(QStringLiteral("scoreA")).toInt() == 0 && played.value(QStringLiteral("scoreB")).toInt() == 1,
           "with the legs");
    const QVariantMap final = current.value(QStringLiteral("rounds")).toList()[1].toMap()
                                  .value(QStringLiteral("matches")).toList()[0].toMap();
    expect(final.value(QStringLiteral("nameA")).toString() == "Dan", "Dan is in the final");
    expect(current.value(QStringLiteral("played")).toInt() == 1, "1 played");
    expect(tournaments.isPlayingMatch(), "still leads back to the tournament after the match");

    // A rematch isn't a tournament match: nothing is taken over.
    expect(game.rematch(), "rematch");
    expect(!tournaments.isPlayingMatch(), "a rematch ends the tournament match");
    winMatch(game, QStringLiteral("Ann"));
    expect(tournaments.getCurrent().value(QStringLiteral("played")).toInt() == 1, "the rematch doesn't count");

    // Semi-final 2: Ben v Cat, with a bull-off first.
    const QVariantMap semi2 = tournaments.getCurrent().value(QStringLiteral("nextMatches")).toList()[0].toMap();
    expect(semi2.value(QStringLiteral("nameA")).toString() == "Ben", "seed 2 v seed 3");
    expect(tournaments.playMatch(semi2.value(QStringLiteral("number")).toInt(), true), "with a bull-off");
    expect(game.isBullOffActive(), "the bull-off runs");
    expect(tournaments.isPlayingMatch(), "and it is the tournament match");
    game.decideBullOff(1);
    expect(!game.isBullOffActive() && tournaments.isPlayingMatch(), "the match starts, still the tournament's");
    winMatch(game, QStringLiteral("Ben"));

    // The final.
    current = tournaments.getCurrent();
    const QVariantList next = current.value(QStringLiteral("nextMatches")).toList();
    expect(next.size() == 1 && next[0].toMap().value(QStringLiteral("stage")).toString() == "Final", "the final is next");
    expect(tournaments.playMatch(next[0].toMap().value(QStringLiteral("number")).toInt(), false), "final started");
    winMatch(game, QStringLiteral("Ben"));
    current = tournaments.getCurrent();
    expect(current.value(QStringLiteral("finished")).toBool(), "the tournament is finished");
    expect(current.value(QStringLiteral("winnerName")).toString() == "Ben", "Ben wins it");
    expect(won.count() == 1 && won[0][1].toString() == "Ben", "tournamentWon signalled");
    expect(!tournaments.playMatch(0, false), "nothing left to play");

    const QVariantList list = tournaments.getTournaments();
    expect(list.size() == 1 && list[0].toMap().value(QStringLiteral("winnerName")).toString() == "Ben",
           "the list shows the winner");
    const QVariantList fame = tournaments.getHallOfFame();
    expect(fame.size() == 1 && fame[0].toMap().value(QStringLiteral("titles")).toInt() == 1, "hall of fame");

    // The games count as normal games.
    expect(db.getGameHistory().size() == 4, "3 tournament games and the rematch saved");

    // Loaded again from the database: the same.
    TournamentController reloaded(&db, &game);
    expect(reloaded.openTournament(id), "opened again");
    expect(reloaded.getCurrent().value(QStringLiteral("winnerName")).toString() == "Ben"
               && reloaded.getCurrent().value(QStringLiteral("played")).toInt() == 3,
           "rebuilt from the database");
}

void testLeagueAndOtherGames()
{
    storage::Database db;
    db.open(":memory:");
    const int ann = db.addPlayer("Ann");
    const int ben = db.addPlayer("Ben");
    const int cat = db.addPlayer("Cat");

    GameController game(&db);
    TournamentController tournaments(&db, &game);
    const int league = static_cast<int>(TournamentController::Format::League);
    const int x01 = static_cast<int>(GameController::GameType::X01);

    expect(tournaments.createTournament("Two", league, ids({ ann, ben }), x01, quickX01(), 0, 0, false) < 0,
           "a league needs 3");
    expect(!tournaments.checkSetup(league, 2, 0, 0).isEmpty(), "and says so");
    expect(tournaments.checkSetup(league, 3, 0, 0).isEmpty(), "3 are fine");
    expect(tournaments.createTournament("Dup", league, ids({ ann, ann, ben }), x01, quickX01(), 0, 0, false) < 0,
           "no player twice");
    expect(tournaments.createTournament("Ghost", league, ids({ ann, ben, 999 }), x01, quickX01(), 0, 0, false) < 0,
           "no unknown players");

    const int id = tournaments.createTournament("League", league, ids({ ann, ben, cat }), x01, quickX01(), 0, 0, true);
    expect(id > 0, "league created (shuffled)");
    QVariantMap current = tournaments.getCurrent();
    expect(current.value(QStringLiteral("groupMatches")).toList().size() == 3, "3 matches");
    expect(current.value(QStringLiteral("groups")).toList().size() == 1, "one table");

    // Start a tournament match, then a different game: no longer the tournament's.
    const int first = current.value(QStringLiteral("nextMatches")).toList()[0].toMap().value(QStringLiteral("number")).toInt();
    expect(tournaments.playMatch(first, false), "league match started");
    expect(game.startMatch(ids({ ann, ben, cat }), x01, quickX01()), "another game");
    expect(!tournaments.isPlayingMatch(), "the other game isn't the tournament's");
    winMatch(game, QStringLiteral("Cat"));
    expect(tournaments.getCurrent().value(QStringLiteral("played")).toInt() == 0, "and doesn't count");

    // Play all three: the first named always wins.
    for (int guard = 0; guard < 5; ++guard) {
        const QVariantList next = tournaments.getCurrent().value(QStringLiteral("nextMatches")).toList();
        if (next.isEmpty()) {
            break;
        }
        const QVariantMap match = next[0].toMap();
        expect(tournaments.playMatch(match.value(QStringLiteral("number")).toInt(), false), "league match");
        winMatch(game, match.value(QStringLiteral("nameA")).toString());
    }
    current = tournaments.getCurrent();
    expect(current.value(QStringLiteral("finished")).toBool(), "league finished");
    const QVariantList table = current.value(QStringLiteral("groups")).toList()[0].toMap()
                                   .value(QStringLiteral("standings")).toList();
    expect(table.size() == 3 && table[0].toMap().value(QStringLiteral("rank")).toInt() == 1, "table ranked");
    int points = 0;
    for (const QVariant &row : table) {
        points += row.toMap().value(QStringLiteral("points")).toInt();
    }
    expect(points == 6, "2 points per match");
    expect(current.value(QStringLiteral("winnerName")).toString() == table[0].toMap().value(QStringLiteral("name")).toString(),
           "the top of the table wins");

    expect(tournaments.removeTournament(id), "removed");
    expect(tournaments.getTournaments().isEmpty() && tournaments.getCurrent().isEmpty(), "and gone");
    expect(db.getGameHistory().size() == 4, "its games stay in the history");
}

void testGroups()
{
    storage::Database db;
    db.open(":memory:");
    QVariantList players;
    for (const char *name : { "A1", "B1", "B2", "A2", "A3", "B3" }) {
        players.append(db.addPlayer(name));
    }
    GameController game(&db);
    TournamentController tournaments(&db, &game);
    const int groups = static_cast<int>(TournamentController::Format::GroupsKnockout);

    expect(!tournaments.checkSetup(groups, 6, 2, 3).isEmpty(), "everybody of a group can't go through");
    expect(!tournaments.checkSetup(groups, 5, 2, 1).isEmpty(), "groups of at least 3");
    const int id = tournaments.createTournament("Groups", groups, players,
                                                static_cast<int>(GameController::GameType::X01), quickX01(), 2, 1, false);
    expect(id > 0, "groups + knockout created");
    QVariantMap current = tournaments.getCurrent();
    expect(current.value(QStringLiteral("groups")).toList().size() == 2, "two groups");
    expect(current.value(QStringLiteral("rounds")).toList().size() == 1, "a final for the 2 group winners");
    expect(current.value(QStringLiteral("total")).toInt() == 7, "3 + 3 + final");

    for (int guard = 0; guard < 10; ++guard) {
        const QVariantList next = tournaments.getCurrent().value(QStringLiteral("nextMatches")).toList();
        if (next.isEmpty()) {
            break;
        }
        const QVariantMap match = next[0].toMap();
        // Whoever's name sorts first wins: A1 and B1 top their groups.
        const QString a = match.value(QStringLiteral("nameA")).toString();
        const QString b = match.value(QStringLiteral("nameB")).toString();
        expect(tournaments.playMatch(match.value(QStringLiteral("number")).toInt(), false), "match");
        winMatch(game, a.mid(1) < b.mid(1) ? a : b);
    }
    current = tournaments.getCurrent();
    const QVariantMap final = current.value(QStringLiteral("rounds")).toList()[0].toMap()
                                  .value(QStringLiteral("matches")).toList()[0].toMap();
    expect(final.value(QStringLiteral("nameA")).toString() == "A1" && final.value(QStringLiteral("nameB")).toString() == "B1",
           "the group winners meet in the final");
    expect(current.value(QStringLiteral("finished")).toBool(), "finished");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testKnockoutThroughGames();
    testLeagueAndOtherGames();
    testGroups();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All tests passed.\n";
    return 0;
}
