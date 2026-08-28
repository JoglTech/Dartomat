# Dartomat — Project Plan

Status tracker for implementing the app on top of the scaffold from
`Dartomat_App_Architecture.md`. Scaffold (CMake structure, empty
placeholder classes, minimal QML shell) is done. Everything below is
**not implemented yet** — check items off as you go.

Order follows the dependency graph: Core has no dependencies, so it comes
first. Device and Storage only depend on Core, so they can be done in
either order (or interleaved) once Core is ready. App comes last since it
depends on all three.

---

## Phase 1 — Core: Game Domain (`core/game/`)

### Decisions (locked in 2026-08-28)

- **Variant**: configurable X01 — starting score (301/501/701/...) is a parameter, not hardcoded.
- **Checkout rule**: configurable parameter — double out / straight out / master out.
- **Legs & sets**: fully tracked now — a match has sets, a set has legs, both `legsToWin`/`setsToWin` are configurable parameters.
- **Players**: 1–N players per game (solo practice is a valid game).
- **Turn size**: fixed 3 darts per turn.
- **Leg starter**: alternates each leg. The very first leg of a match is started by the first player in the players list.
- **Undo**: full undo stack — can step back through every recorded throw in the current leg (or further), not just the last one.
- **Dart data model**: a throw is stored as `sector` (1–20, or 25 for bull) + `ring` (single/double/treble/outer-bull/inner-bull); point value is derived from that, not stored directly.
- **GameState**: expanded now to cover leg/set/match completion (see task below), not just Not Started/In Progress/Finished.
- **Bust rule**: derived from the checkout rule — bust (turn's score change discarded, turn passes) when the resulting score is `< 0`, or `== 0` on a dart that doesn't satisfy the active checkout rule (e.g. not a double, when double-out is active), or (double-out only) `== 1` since no possible finish remains.
- **Bullseye**: inner bull (50) counts as a valid "double" for double-out checkout purposes.

### Tasks

- [x] `Dart`: add `sector` (int, 1–20 or 25) and `ring` (enum: Single/Double/Treble/OuterBull/InnerBull) fields
- [x] `Dart`: add a method to compute the point value of one throw from `sector`/`ring`
- [x] `Dart`: add a method to report whether the throw counts as a "double" (for checkout validation — includes inner bull)
- [x] `Player`: add fields (name, id, current score, throw history for the current leg)
- [x] `Player`: add methods to record a throw and query current score
- [x] `GameState`: expand enum — e.g. `NotStarted`, `InProgress`, `LegFinished`, `SetFinished`, `MatchFinished`
- [x] Add a `CheckoutRule` enum (DoubleOut/StraightOut/MasterOut) — likely lives in `GameState.h` or its own header
- [x] `GameEngine`: constructor/start-game takes config: players list, starting score, checkout rule, legs-to-win-a-set, sets-to-win-a-match
- [x] `GameEngine`: implement player rotation within a leg (3 darts per turn, then next player)
- [x] `GameEngine`: implement recording a dart throw and advancing turn/leg/set/match state
- [x] `GameEngine`: implement the bust rule described above
- [x] `GameEngine`: implement checkout / leg-won detection using the active `CheckoutRule`
- [x] `GameEngine`: implement leg → set → match progression (start next leg, alternate leg starter, roll into next set, detect match won)
- [x] `GameEngine`: implement a full undo stack (undo last throw, repeatable)
- [x] Write real unit tests in `tests/test_game.cpp` covering: normal scoring, bust conditions, each checkout rule, leg/set/match progression, leg-starter alternation, undo (replace the placeholder)

### Implementation notes

- Progression is **not** automatic on checkout: `recordThrow()` stops at `LegFinished`/`SetFinished`/`MatchFinished` and leaves state there. A new method `GameEngine::startNextLeg()` must be called explicitly (e.g. once the UI has shown a "leg won" screen and the user taps continue) to reset scores/throw history and move to the next leg or set. This wasn't spelled out in the original task list — flagging it since it's a design call: if you'd rather auto-advance immediately, this is the method to change.
- The undo stack is cleared on `startNextLeg()` — undo only ever reverts throws within the *current* leg, not across a leg boundary.
- Getters across `Dart`/`Player`/`GameEngine` use a `getX()` prefix (e.g. `getScore()`, `getState()`), per your convention — `isDouble()` kept its `isX` form as a boolean predicate rather than becoming `getIsDouble()`.

## Phase 2 — Core: Scoring (`core/scoring/`)

- [ ] `Score`: define fields (raw value, multiplier applied, resulting points)
- [ ] `ScoringEngine`: implement mapping from a raw device hit (sector + ring) to a `Score`
- [ ] `ScoringEngine`: implement validation of impossible/out-of-range hits
- [ ] Decide how `ScoringEngine` and `GameEngine` interact (who calls whom)
- [ ] Add unit tests for scoring edge cases (bullseye, miss, treble 20, etc.)

## Phase 3 — Core: Device Protocol (`core/protocol/`)

- [ ] Define the wire format for messages from the physical dart-scoring device (bytes/JSON/other — depends on your hardware)
- [ ] `DeviceMessage`: define concrete fields (message type, payload)
- [ ] `DeviceCapabilities`: define concrete fields (what the device reports about itself on connect)
- [ ] `DartomatProtocol`: implement encoding (app → device messages, if any)
- [ ] `DartomatProtocol`: implement decoding (device → app messages, e.g. "dart hit sector X")
- [ ] `DartomatProtocol`: implement error/malformed-message handling
- [ ] Write real unit tests in `tests/test_protocol.cpp` covering encode/decode round-trips

## Phase 4 — Device (`device/`)

- [ ] Decide transport: Qt Bluetooth (`qtconnectivity`) vs. something else — this introduces the first new dependency, add it deliberately when you get here
- [ ] `BluetoothManager`: implement device discovery/scanning
- [ ] `BluetoothManager`: implement connect/disconnect
- [ ] `BluetoothManager`: implement sending/receiving raw bytes over the connection
- [ ] `DeviceManager`: wire `BluetoothManager` + `DartomatProtocol` together (raw bytes ↔ typed `DeviceMessage`)
- [ ] `DeviceManager`: expose connection state (disconnected/connecting/connected)
- [ ] `DeviceManager`: expose incoming scoring events to callers
- [ ] Handle reconnect-on-drop behavior

## Phase 5 — Storage (`storage/`)

- [ ] Decide persistence approach (SQLite via Qt SQL module, flat file, etc.) — another deliberate new dependency
- [ ] `Database`: implement open/close and schema creation (players, games, throws/legs tables)
- [ ] `Database`: implement CRUD for players
- [ ] `Database`: implement saving a completed game (players, final scores, throw history)
- [ ] `Database`: implement querying game history
- [ ] `Database`: implement basic statistics queries (average per turn, checkout %, etc.)
- [ ] Decide migration strategy for future schema changes (even if just "bump version, wipe" for now)

## Phase 6 — App Controllers (`app/controllers/`)

- [ ] `GameController`: own a `GameEngine`, expose current state to QML (Q_PROPERTY for score, current player, turn)
- [ ] `GameController`: expose slots/invokables QML can call (start game, undo throw, next player)
- [ ] `GameController`: expose signals QML can react to (score changed, game won, bust)
- [ ] `DeviceController`: own a `DeviceManager`, expose connection state as Q_PROPERTY
- [ ] `DeviceController`: expose signal for incoming scoring events, forward into `GameController`
- [ ] `DeviceController`: expose invokable to start/stop scanning and connect to a device
- [ ] `StatisticsController`: own/access `Database`, expose queryable stats to QML
- [ ] `SettingsController`: define what settings exist (player defaults, device auto-connect, theme, etc.)
- [ ] `SettingsController`: implement load/save (`QSettings` or via `Database`)
- [ ] Register controllers with the QML engine (context properties or `QML_ELEMENT`)

## Phase 7 — QML UI (`app/qml/`)

- [ ] `theme/Colors.qml`, `Fonts.qml`: fill in the real palette/typography (placeholders exist)
- [ ] `components/Dartboard.qml`: build the visual dartboard (static first, interactive later if needed)
- [ ] `components/ScoreDisplay.qml`: bind to `GameController` score properties
- [ ] `components/PlayerCard.qml`: bind to player name/score/turn-indicator
- [ ] `components/ConnectionIndicator.qml`: bind to `DeviceController` connection state
- [ ] `pages/HomePage.qml`: real navigation entry point (start game, view stats, settings)
- [ ] `pages/PlayersPage.qml`: add/remove/select players before starting a game
- [ ] `pages/GamePage.qml`: assemble `Dartboard` + `ScoreDisplay` + `PlayerCard`s, wire to `GameController`
- [ ] `pages/StatisticsPage.qml`: bind to `StatisticsController`
- [ ] `pages/SettingsPage.qml`: bind to `SettingsController`
- [ ] `App.qml`: replace the single `HomePage` `StackView` root with real navigation between all pages

## Phase 8 — Testing & Polish

- [ ] Expand `tests/` beyond `test_game`/`test_protocol` if new testable units emerge (e.g. a `test_scoring`)
- [ ] Manual end-to-end test: fake/mock device input → full game playthrough → stats saved
- [ ] Error handling pass: device disconnects mid-game, invalid throws, empty player list, etc.
- [ ] App icon, window title/metadata cleanup
- [ ] Decide packaging/deployment approach (macOS `.app` bundling, `windeployqt`/`macdeployqt`, etc.)

---

## Notes

- Keep Core Qt-free — if a Core class starts wanting Qt (signals/slots, containers), that logic belongs in a controller instead.
- Add new dependencies only at the phase that actually needs them (Bluetooth in Phase 4, a DB library in Phase 5) — don't pull them in early.
- Follow the existing conventions: `.h` headers, camelCase variables, `m`-prefixed members, `#ifndef` include guards.
