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

- [ ] Decide which game variant(s) to support first (e.g. X01 — 301/501/701) and note it here
- [ ] `Dart`: add fields for a single throw (segment value, ring/multiplier: single/double/treble, bullseye handling)
- [ ] `Dart`: add a method to compute the point value of one throw
- [ ] `Player`: add fields (name, id, running score, throw history)
- [ ] `Player`: add methods to record a throw and query current score
- [ ] `GameState`: extend enum if needed (e.g. `WaitingForPlayers`, per-leg/set states)
- [ ] `GameEngine`: decide turn structure (3 darts per turn, player rotation)
- [ ] `GameEngine`: implement starting a game (players, starting score)
- [ ] `GameEngine`: implement recording a dart throw and advancing turn state
- [ ] `GameEngine`: implement bust detection (score below zero / below 2 for X01)
- [ ] `GameEngine`: implement checkout / win detection rules
- [ ] `GameEngine`: implement undo of the last throw (useful for manual correction)
- [ ] Write real unit tests in `tests/test_game.cpp` covering the above (replace the placeholder)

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
