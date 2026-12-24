#ifndef DARTOMAT_STORAGE_DATABASE_H
#define DARTOMAT_STORAGE_DATABASE_H

#include <QSqlDatabase>
#include <optional>
#include <string>
#include <vector>

#include "core/game/Dart.h"
#include "core/game/Game.h"
#include "core/game/GameState.h"

namespace dartomat::storage {

// A persistent player identity. Not to be confused with core::Player,
// whose id is just an in-game turn-order index reset every match -- this
// id is stable across games, used to look up a player's history/stats.
struct StoredPlayer
{
    int id = 0;
    std::string name;
};

// One dart thrown during a completed game, as saved. isCheckoutAttempt/
// isSuccessfulCheckout are provided by the caller (whoever orchestrated
// the game -- eventually GameController) since only GameEngine's live
// rules know whether a given throw was actually a shot at finishing the
// leg; Storage doesn't re-derive that from sector/ring alone.
// Where a dart's field came from -- for the board's accuracy.
enum class DartSource
{
    Unknown = 0,   // saved before this was recorded
    Board = 1,     // detected by a board (or the app's own cameras), kept as it was
    Corrected = 2, // entered or changed by hand while a board was connected: it got this one wrong or missed it
    Manual = 3     // by hand without a board (or the simulator), and misses filled in on "Next"
};

struct RecordedThrow
{
    int playerId = 0;
    int setNumber = 0;
    int legNumber = 0;
    int sector = 0;
    core::Ring ring = core::Ring::Miss;
    bool isCheckoutAttempt = false;
    bool isSuccessfulCheckout = false;
    DartSource source = DartSource::Unknown;
    // The board wasn't sure about it (may be the neighbouring field). Shown
    // while the turn lasts; not stored.
    bool uncertain = false;
};

// A completed game, in full: used both as the input to saveCompletedGame()
// and the output of getGameDetails(). id/playedAt are ignored on save
// (assigned by the database) and populated on retrieval.
struct GameResult
{
    int id = 0;
    std::string playedAt;
    core::GameConfig config;
    std::vector<int> playerIds;       // storage player ids, in turn order
    std::vector<int> setsWonByPlayer; // parallel to playerIds
    int winnerPlayerId = 0;
    std::vector<RecordedThrow> throws; // full chronological match history
};

// A lightweight summary of a completed game for history listings --
// same shape as GameResult but with resolved player names instead of ids,
// and without the (potentially large) throw history.
struct GameSummary
{
    int id = 0;
    std::string playedAt;
    core::GameConfig config;
    std::vector<StoredPlayer> players; // parallel to setsWonByPlayer
    std::vector<int> setsWonByPlayer;
    int winnerPlayerId = 0;
};

struct PlayerStatistics
{
    // Every game type.
    int gamesPlayed = 0;
    int gamesWon = 0;

    // X01 games only.
    int totalThrows = 0;
    int totalPoints = 0;
    double threeDartAverage = 0.0; // 0 if totalThrows == 0

    int checkoutAttempts = 0;
    int successfulCheckouts = 0;
    double checkoutPercentage = 0.0; // 0 if checkoutAttempts == 0
};

// A local tournament as saved: who plays (in seed order), how, and the
// results in the order they were recorded. The schedule itself isn't stored
// -- core::Tournament rebuilds it from these.
struct StoredTournamentResult
{
    int matchNumber = 0;
    int winnerSeed = 0; // index into StoredTournament::playerIds
    int scoreA = 0;
    int scoreB = 0;
    int gameId = -1;
};

struct StoredTournament
{
    int id = 0;
    std::string name;
    std::string createdAt; // ISO 8601, UTC
    int format = 0;        // core::TournamentFormat
    int groupCount = 0;
    int advancePerGroup = 0;
    core::GameConfig config; // every match is played with this
    std::vector<int> playerIds; // seed order
    std::vector<StoredTournamentResult> results;
    bool finished = false;
    int winnerPlayerId = -1;
};

// Persists players, completed games and their throw history, and computes
// basic per-player statistics from that history. Uses SQLite (via Qt SQL)
// internally, but its public API is deliberately plain std:: types, not
// Qt types -- callers convert to Qt types themselves at the controller
// boundary.
class Database
{
public:
    Database();
    ~Database();

    // Opens (creating if necessary) the SQLite database file at path, and
    // creates/resets the schema as needed -- see the migration note in
    // Database.cpp. Returns false on failure.
    bool open(const std::string &path);
    void close();
    bool isOpen() const;

    // Players
    int addPlayer(const std::string &name); // returns the new player's id, or -1 on failure
    bool renamePlayer(int playerId, const std::string &newName);
    bool removePlayer(int playerId);
    std::optional<StoredPlayer> getPlayer(int playerId) const;
    std::vector<StoredPlayer> getAllPlayers() const;

    // Games
    int saveCompletedGame(const GameResult &result); // returns the new game's id, or -1 on failure
    std::vector<GameSummary> getGameHistory() const;
    std::optional<GameResult> getGameDetails(int gameId) const;

    // Statistics
    PlayerStatistics getPlayerStatistics(int playerId) const;
    // How the board did over all saved games: darts it detected right
    // (kept as they were) and darts that had to be corrected or entered by
    // hand while it was connected.
    struct BoardAccuracy
    {
        int detected = 0;
        int corrected = 0;
    };
    BoardAccuracy getBoardAccuracy() const;

    // Every game the player took part in, oldest first, with all throws.
    std::vector<GameResult> getPlayerGames(int playerId) const;

    // Tournaments
    // Returns the new tournament's id (results are ignored), or -1.
    int addTournament(const StoredTournament &tournament);
    bool addTournamentResult(int tournamentId, const StoredTournamentResult &result);
    bool setTournamentWinner(int tournamentId, int winnerPlayerId);
    bool removeTournament(int tournamentId);
    std::optional<StoredTournament> getTournament(int tournamentId) const;
    // Newest first, with their results.
    std::vector<StoredTournament> getTournaments() const;

private:
    bool ensureSchema();

    std::string mConnectionName;
    QSqlDatabase mDb;
};

} // namespace dartomat::storage

#endif // DARTOMAT_STORAGE_DATABASE_H