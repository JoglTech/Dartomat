# Dartomat — Project Plan

Status tracker for implementing the app on top of the scaffold from
`Dartomat_App_Architecture.md`. Scaffold (CMake structure, empty
placeholder classes, minimal QML shell) is done. Check items off as you
go — unchecked items are not implemented yet.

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
- **Turn hand-over is explicit** (changed 2026-11-12, after Phase 7): after the 3rd dart or a bust the turn is only marked *complete*. `GameEngine::endTurn()` / `GameController::nextTurn()` passes it on, via the "Next" button now and later via a board event such as "darts pulled out". Hits that arrive while the turn is complete are ignored, so a board detecting something while the darts are being pulled can't score for anyone. "Next" before the 3rd dart records the remaining darts as misses. The board's `TAKEOUT` message is wired to `GameController::handleBoardTakeout()`, which acts like "Next" but is ignored while no dart of the current turn was detected yet (a late takeout of the previous player's darts must not end the new turn with three misses).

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

### Decisions (locked in 2026-09-03)

- **ScoringEngine's role**: given Phase 1's `Dart` already computes `getPoints()`/`isDouble()`, `ScoringEngine` is *not* a duplicate scoring calculator. It's a validation gatekeeper: turns a raw `(sector, ring)` hit into a `Dart`, or rejects it if that combination isn't possible on a real board.
- **Score's meaning**: a validation result wrapping a `Dart` — either valid (holds a `Dart`) or invalid (holds nothing usable), functioning like a named `optional<Dart>`. No separate error-reason field.
- **Invalid-hit reporting**: optional/nullable style, no exceptions — `Score::isValid()` is false and `getDart()` is meaningless, no error string attached.
- **Validation rule**: sector must follow the same convention `Dart.h` already documents — 1–20 for Single/Double/Treble, exactly 25 for OuterBull/InnerBull, exactly 0 for Miss. Anything else is invalid.
- **ScoringEngine ↔ GameEngine interaction**: one-way, upstream only. Whatever produces raw hits (later: `DeviceController`) calls `ScoringEngine::validate()` first to get a `Dart`, then passes that into `GameEngine::recordThrow()`. `GameEngine` never calls `ScoringEngine` and does not re-validate.

### Tasks

- [x] `Score`: validation-result type wrapping a `Dart` (`isValid()` / `getDart()`)
- [x] `ScoringEngine`: implement `validate(sector, ring)` mapping a raw device hit to a `Score`
- [x] `ScoringEngine`: implement validation of impossible/out-of-range hits (see rule above)
- [x] Decide how `ScoringEngine` and `GameEngine` interact (who calls whom) — see Decisions
- [x] Add unit tests for scoring edge cases (bullseye, miss, treble 20, out-of-range sectors, non-canonical bull/miss sectors) in a new `tests/test_scoring.cpp` target

### Implementation notes

- `core/CMakeLists.txt` was missing `scoring/Score.cpp` from the original scaffold (Score used to be header-only) — added it, otherwise the link failed.
- New `test_scoring` CTest target registered in `tests/CMakeLists.txt`, following the same plain-executable-no-framework style as `test_game`/`test_protocol`.

## Phase 3 — Core: Device Protocol (`core/protocol/`)

> Moved 2026-12-09: the protocol code and the `Ring` type now live in `../Dartomat_common/` (namespace `dartomat::common`), shared with the detection. `core::Ring` remains as an alias.

### Decisions (locked in 2026-09-03)

- **Hardware status**: no real device/firmware exists yet — designed from scratch.
- **Wire format**: simple, human-readable, line-based text (not binary/JSON) — easy to fake, log, and debug by hand; easy to change once real hardware exists. One line = one message, first token = command:
  ```
  HIT <sector> <RING>                                        device -> app
  CAPABILITIES <id> <fw> <proto> <model> <battery%> <RING,RING,...>
  HEARTBEAT                                                   either direction
  ERROR <code> <message text>                                 device -> app
  TAKEOUT                                                     device -> app
  PROBLEM <code> <message text>                               device -> app
  READY                                                       device -> app
  ```
  `RING` is one of `MISS`/`SINGLE`/`DOUBLE`/`TREBLE`/`OUTER_BULL`/`INNER_BULL` (the wire-format token for `core::Ring`).
- **Message types**: `Hit`, `Capabilities`, `Heartbeat`, `Error`, `Takeout` (added 2026-11-12: darts pulled out of the board = turn over, see the explicit turn hand-over in Phase 1). No separate "connection" message — the first `CAPABILITIES` message received after connecting doubles as the handshake, keeping this to one fewer type.
- **Lasting problems** (added 2026-12-21): `ERROR` is about a single event and shown briefly. `PROBLEM` (e.g. too dark) lasts until `READY` and is shown as a banner on every page.
- **Direction**: receive-only in practice for this phase — nothing sends app → device commands yet. `DartomatProtocol::encode()` is still fully implemented (not a stub) so the format round-trips and is properly testable, and so `DeviceManager` (Phase 4) has a real hook once an actual command is needed.
- **DeviceCapabilities fields**: device id, firmware version, protocol version, board model, battery percent, and which `Ring` types the device can actually distinguish.
- **Parse failure vs. device error**: `DartomatProtocol::decode()` returns `std::optional<DeviceMessage>` — `std::nullopt` for a line that can't be parsed at all (garbled/corrupted/unknown), matching `Score`'s optional-result pattern from Phase 2. A well-formed `ERROR` line from the device is a *successful* decode into a `DeviceMessage` of type `Error`.

### Tasks

- [x] Define the wire format for messages from the physical dart-scoring device — see above
- [x] `DeviceMessage`: define concrete fields (message type, payload) — factory methods per type (`hit`/`capabilities`/`heartbeat`/`error`), only the fields matching `getType()` are meaningful
- [x] `DeviceCapabilities`: define concrete fields (what the device reports about itself on connect)
- [x] `DartomatProtocol`: implement encoding (app → device messages, if any)
- [x] `DartomatProtocol`: implement decoding (device → app messages, e.g. "dart hit sector X")
- [x] `DartomatProtocol`: implement error/malformed-message handling
- [x] Write real unit tests in `tests/test_protocol.cpp` covering encode/decode round-trips

### Implementation notes

- **`DeviceMessage::hit()` carries raw `(sector, ring)`, not a `Dart`.** This matters: Phase 2 established that raw hits must pass through `ScoringEngine::validate()` before becoming a trustworthy `Dart`. If `DeviceMessage` built a `Dart` directly during protocol decoding, that validation gate would be bypassed for anything coming off the wire. So the pipeline stays: raw text → `DartomatProtocol::decode()` → `DeviceMessage` (raw sector/ring) → caller extracts them → `ScoringEngine::validate()` → `Dart` → `GameEngine::recordThrow()`.
- **Known limitation of the text format**: `boardModel` and other string fields can't contain spaces (naive whitespace tokenizing), and an empty `supportedRings` list doesn't round-trip (the trailing token would be empty, which `operator>>` can't extract). Fine for a placeholder against no real hardware; revisit if/when a real device's needs don't fit.
- `core/CMakeLists.txt` needed `protocol/DeviceMessage.cpp` added (it was header-only in the scaffold, like `Score.h` was before Phase 2).

## Phase 4 — Device (`device/`)

### Decisions (locked in 2026-09-03)

- **Transport**: BLE (`Qt6::Bluetooth`, `QLowEnergyController`), not Classic/RFCOMM — Qt Bluetooth doesn't support Classic on macOS/iOS at all, so Classic would be unusable on this dev machine.
- **BLE UUID scheme**: Nordic UART Service (NUS) UUIDs — a de-facto standard for "BLE acting like a serial port" that many off-the-shelf BLE-UART bridge modules already implement, so compatible real hardware could work with zero protocol changes.
- **Device discovery**: filter scan results by the advertised NUS service UUID, not device name.
- **Reconnect-on-drop**: automatic — on an unexpected disconnect, `DeviceManager` retries against the same device on a fixed interval until it succeeds or the caller explicitly calls `disconnectFromDevice()`.
- **First new dependency added deliberately**: `find_package(Qt6 REQUIRED COMPONENTS Bluetooth)`, added only to `device/CMakeLists.txt` (and to `app/CMakeLists.txt` too, but only because Qt's `qt_add_executable` finalize step needs every transitively-linked Qt module declared somewhere it can see, not because `app/` uses Bluetooth APIs directly).

### Tasks

- [x] Decide transport: Qt Bluetooth (`qtconnectivity`) vs. something else
- [x] `BluetoothManager`: implement device discovery/scanning
- [x] `BluetoothManager`: implement connect/disconnect
- [x] `BluetoothManager`: implement sending/receiving raw bytes over the connection
- [x] `DeviceManager`: wire `BluetoothManager` + `DartomatProtocol` together (raw bytes ↔ typed `DeviceMessage`)
- [x] `DeviceManager`: expose connection state (disconnected/connecting/connected)
- [x] `DeviceManager`: expose incoming scoring events to callers
- [x] Handle reconnect-on-drop behavior

### Implementation notes

- **`device/` now depends on Qt** (`Qt6::Core`, `Qt6::Bluetooth`), as planned — `core/` stays completely Qt-free. `BluetoothManager` and `DeviceManager` are `QObject`s using Qt signals, since Qt Bluetooth's own API is inherently async/signal-based and this is exactly the shape `app/controllers/DeviceController` (Phase 6) will want to connect to directly.
- **`BluetoothManager`'s contract**: it's a "dumb" raw-bytes transport — it knows nothing about the Dartomat wire protocol. Any error it can't recover from also results in a `disconnected()` emission, so `DeviceManager` only has one path to react to ("not usable right now"), not a separate error-vs-disconnect matrix.
- **`DeviceManager::hit` events carry raw `(sector, ring)`**, matching the Phase 3 decision — callers are expected to run them through `core::ScoringEngine::validate()` before treating them as a trustworthy `core::Dart`. `DeviceManager` deliberately does *not* call `ScoringEngine` itself, keeping the one-way pipeline from Phase 2/3 intact.
- **Heartbeat messages are decoded but produce no signal** — they're pure keep-alive with no payload, and there's no liveness-timeout feature (only link-drop triggers reconnect). `Error` messages from the device *do* get a `deviceErrorReceived(code, message)` signal, since dropping already-decoded error info silently would be a real feature gap, not just scope discipline.
- **Only 3 connection states** (`Disconnected`/`Connecting`/`Connected`), matching the task list exactly — an automatic reconnect attempt is just another `Connecting` transition, no separate `Reconnecting` state.
- **macOS-specific fix required for BLE to work at all**: added `app/Info.plist.in` with `NSBluetoothAlwaysUsageDescription` set, wired via `MACOSX_BUNDLE_INFO_PLIST`. Without this key, macOS terminates the app the instant it touches any Bluetooth API — not a hypothetical, it's how Apple's privacy protections work. This pulled in a few standard bundle identifier/version `MACOSX_BUNDLE_*` variables as a side effect of having a custom Info.plist at all; kept minimal.
- **No unit tests added for this phase** (unlike Phases 1–3) — the task list itself doesn't ask for one, and `BluetoothManager`/`DeviceManager`'s real logic is inherently tied to Qt Bluetooth's async signal-driven API and actual hardware, neither of which is mockable here without pulling in a mocking framework. `DeviceManager`'s line-buffering (`onDataReceived`/`handleLine`) is the one piece that's logically pure and testable in isolation — worth revisiting once there's a concrete need (e.g. a bug in it, or real hardware to test end-to-end against).

## Phase 5 — Storage (`storage/`)

### Decisions (locked in 2026-09-04)

- **Persistence approach**: SQLite via the Qt SQL module (`Qt6::Sql`, `QSQLITE` driver — confirmed available in this environment). Second deliberate new dependency after Bluetooth in Phase 4.
- **API style**: `Database`'s public API uses plain `std::`/Core types (`std::string`, `std::vector`, `std::optional`), *not* Qt types — even though it uses `QSqlDatabase`/`QSqlQuery` internally. Controllers convert to Qt types themselves at the boundary (Phase 6).
- **Player records**: a stored player is just `{ id, name }` (`StoredPlayer`) — a stable identity distinct from `core::Player`, whose id is only an in-game turn-order index reset every match.
- **Statistics scope**: 3-dart average and checkout percentage per player, computed from the full stored throw history (not pre-aggregated) — re-derives each throw's points via `core::Dart::getPoints()` rather than duplicating scoring math.
- **Migration strategy**: a single `schema_info(version)` table; on `open()`, a version mismatch destructively drops and recreates every table. Simplest option the plan explicitly allowed — acceptable since there's no real user data to protect yet.
- **Checkout-attempt/success flags are supplied by the caller, not inferred by Storage.** Whether a given throw was a genuine shot at finishing the leg is domain knowledge only `GameEngine`'s live rules have (remaining score, checkout rule in effect); `Database` just stores whatever `RecordedThrow::isCheckoutAttempt`/`isSuccessfulCheckout` it's given.

### Tasks

- [x] Decide persistence approach (SQLite via Qt SQL module, flat file, etc.)
- [x] `Database`: implement open/close and schema creation (players, games, throws/legs tables)
- [x] `Database`: implement CRUD for players
- [x] `Database`: implement saving a completed game (players, final scores, throw history)
- [x] `Database`: implement querying game history
- [x] `Database`: implement basic statistics queries (3-dart average, checkout %)
- [x] Decide migration strategy for future schema changes

### Implementation notes

- **Schema**: `schema_info`, `players`, `games`, `game_players` (join table: game ↔ player, turn order, sets won), `throws` (every dart of the match, `throw_order` column preserving exact chronological order since SQLite doesn't guarantee row order otherwise).
- **`GameResult` is dual-purpose**: the input shape for `saveCompletedGame()` and the output shape for `getGameDetails()` (with `id`/`playedAt` populated only on the output side). `GameSummary` is the separate lightweight shape for `getGameHistory()` — resolved player names instead of ids, no throw history — since a history list shouldn't have to load every game's full throw-by-throw data just to render a list.
- **`Database` deliberately doesn't touch `GameEngine`.** It has no way to pull "the full match history" itself, since `GameEngine`/`Player` only retain the *current leg's* throws (cleared each leg via `resetForNewLeg()`, Phase 1). Accumulating a whole match's throws into a `GameResult` before calling `saveCompletedGame()` is Phase 6's job (`GameController`, listening to each throw as it happens) — flagging this now so it isn't a surprise when Phase 6 needs to solve it.
- **`removePlayer()` doesn't cascade or restrict**: SQLite doesn't enforce foreign keys unless explicitly turned on, and this doesn't. Deleting a player who has game history leaves their old games/throws pointing at a now-missing player id. Fine for now (noted in code); revisit if it becomes a real problem.
- **Each `Database` instance gets its own unique Qt SQL connection name** (an incrementing counter) — `QSqlDatabase::addDatabase()` uses a global named-connection registry, so multiple instances (e.g. in tests) would otherwise collide.
- **New `tests/test_storage.cpp`** (unlike Phase 4, this phase's logic isn't hardware-dependent, so it's fully testable): open/close, player CRUD, save→retrieve round-trip, statistics correctness (including the "no data yet" zero case, not NaN), and — importantly — data actually surviving a close+reopen of the same file, which also verifies the QSQLite plugin loads correctly in this environment. Needs a `QCoreApplication` instance for Qt's plugin loading to work correctly, even though it's a plain non-GUI console test.

## Phase 6 — App Controllers (`app/controllers/`)

### Decisions (locked in 2026-11-12)

- **QML exposure**: every controller is a `QML_ELEMENT` + `QML_SINGLETON` in the `Dartomat` module. Instances are created in `main.cpp` (they need constructor arguments like the shared `Database`) and handed to the engine via a static `create()` factory + `setInstance()`, with C++ ownership.
- **Settings storage**: `QSettings` (platform-native, a plist on macOS) — the database stays purely players/games/stats. Setters write through immediately, there is no separate save step.
- **Hit flow**: wired in C++ — `main.cpp` connects `DeviceController::hitReceived` to `GameController::recordHit`. `GameController` runs `ScoringEngine::validate()` and is the single entry point for hits, whether from the board or entered by hand later. QML never forwards hits.
- **Saving a match**: not automatic on checkout. A match-winning checkout puts the controller in `awaitingConfirmation`. The finishing throw can still be undone in that state (e.g. the board mis-detected the checkout dart). `confirmMatchResult()` saves the match and then locks it, so undo is disabled from then on.

### Tasks

- [x] `GameController`: own a `GameEngine`, expose current state to QML (Q_PROPERTY for score, current player, turn)
- [x] `GameController`: expose slots/invokables QML can call (start game, undo throw, next player)
- [x] `GameController`: expose signals QML can react to (score changed, game won, bust)
- [x] `DeviceController`: own a `DeviceManager`, expose connection state as Q_PROPERTY
- [x] `DeviceController`: expose signal for incoming scoring events, forward into `GameController`
- [x] `DeviceController`: expose invokable to start/stop scanning and connect to a device
- [x] `StatisticsController`: own/access `Database`, expose queryable stats to QML
- [x] `SettingsController`: define what settings exist (player defaults, device auto-connect, theme, etc.)
- [x] `SettingsController`: implement load/save (`QSettings` or via `Database`)
- [x] Register controllers with the QML engine (context properties or `QML_ELEMENT`)

### Implementation notes

- **Phase 1 bug fixed**: a bust only reverted the *busting dart*, not the whole turn (e.g. 40 left, S20 then S19 → bust left the player on 21 instead of 40). This went unnoticed because every existing bust test busted on the first dart of the turn. `GameEngine` now tracks the score at the start of the turn (also restored by undo); new tests in `test_game.cpp` cover mid-turn busts.
- **Small `GameEngine` API additions** the controller needed: `recordThrow()` now returns a `ThrowOutcome` (`Ignored`/`Scored`/`Bust`/`Checkout`) so busts can be signalled without re-deriving the rules, `canUndo()`, and a static `canFinishWithOneDart(score, rule)`.
- **Checkout-attempt flag** (for the Phase 5 stats): a throw counts as an attempt when the remaining score *before* it could be finished with one dart under the active rule (e.g. even ≤ 40 or 50 under double-out). The board can't report what the player was aiming at, so this is the best available approximation.
- **Match log**: `GameController` keeps every `RecordedThrow` of the match, because `GameEngine` forgets throws at each leg reset. On undo it pops the last entry. That stays in sync because the engine's undo stack never crosses a leg.
- **`nextPlayer()`** is "end turn early": it records the remaining darts of the turn as misses (e.g. a bounce-out the board never saw), so undo and stats keep working unchanged.
- **New `PlayerController`** (not in the original task list): the players page needs add/rename/remove/list of stored players, which fits none of the four planned controllers. Names are trimmed, and empty or duplicate names (ignoring case) are rejected.
- **`StatisticsController.dataChanged`** fires after a saved match or a roster change, so QML bindings can re-query.
- **Auto-connect**: if enabled and a device is remembered, `DeviceController` scans on launch and connects as soon as that device shows up. The device id is the BLE UUID on macOS, which never exposes MAC addresses.
- **Database file**: `QStandardPaths::AppDataLocation/dartomat.sqlite`. If it fails to open, the app still starts and the controllers degrade gracefully.
- `app/CMakeLists.txt` puts `app/controllers/` on the include path, because the generated QML type registration code includes the controller headers by bare file name.
- **New `tests/test_game_controller.cpp`**: start validation, invalid/ignored hits, bust/`nextPlayer`, the full confirm-then-save flow including undoing a mis-detected checkout, multi-leg logs and abandon. GameController is compiled directly into the test, since the app is an executable, not a library.

## Phase 7 — QML UI (`app/qml/`)

### Decisions (locked in 2026-11-12)

- **Target devices**: mainly tablets and notebooks, but phones must be usable too. Every page is responsive: from `Theme.wideBreakpoint` (760 px) content sits side by side; below that it stacks in one column. Anything tappable is at least 44 px (`Theme.touchTarget`).
- **Manual dart entry** (there's no hardware yet): both a clickable dartboard and a number keypad, switchable on the game page. Both call the same `GameController.recordHit()` as the board does.
- **Language**: English, every string wrapped in `qsTr()` for later translations.
- **Theme**: light + dark palettes in `Colors.qml`, driven by `SettingsController.theme`. "System" follows the OS appearance.

### Tasks

- [x] `theme/Colors.qml`, `Fonts.qml`: fill in the real palette/typography (placeholders exist)
- [x] `components/Dartboard.qml`: build the visual dartboard (static first, interactive later if needed)
- [x] `components/ScoreDisplay.qml`: bind to `GameController` score properties
- [x] `components/PlayerCard.qml`: bind to player name/score/turn-indicator
- [x] `components/ConnectionIndicator.qml`: bind to `DeviceController` connection state
- [x] `pages/HomePage.qml`: real navigation entry point (start game, view stats, settings)
- [x] `pages/PlayersPage.qml`: add/remove/select players before starting a game
- [x] `pages/GamePage.qml`: assemble `Dartboard` + `ScoreDisplay` + `PlayerCard`s, wire to `GameController`
- [x] `pages/StatisticsPage.qml`: bind to `StatisticsController`
- [x] `pages/SettingsPage.qml`: bind to `SettingsController`
- [x] `App.qml`: replace the single `HomePage` `StackView` root with real navigation between all pages

### Implementation notes

- **Qt Quick Controls style is forced to Basic** (`main.cpp`). The native macOS style ignores custom palettes and backgrounds. Basic draws every stock control (ComboBox, SpinBox, CheckBox, dialogs) from the window palette that `Main.qml` fills from the theme.
- **Phase 6 bug found and fixed while checking the UI**: `SettingsController` had a default constructor. For a default-constructible `QML_SINGLETON`, the QML engine creates its *own* instance and ignores `create()`, so QML and C++ silently used two different settings objects (theme and last line-up didn't reach the UI). The constructor now requires its argument, guarded by a `static_assert`.
- **Dartboard geometry is deliberately not to scale**: the treble, double and bull rings are much wider than on a real board, so they're hittable with a finger on a phone. The board's surround counts as a miss. Markers numbered 1–3 show the current turn's darts at the middle of their segment, because only sector/ring are known, not the exact position.
- **Navigation lives in `App.qml` only**: pages emit intent signals (`backClicked`, `gameStarted`, …) and App decides what to push. Starting a game *replaces* the setup page, so "back" from a game goes home (the match keeps running and can be resumed from there).
- **Leg/set/match results are an overlay on the game page**, driven by `GameController.state`. It offers "Undo last dart" (a mis-detected checkout) next to "Next leg" / "Confirm & save". After saving it offers "Rematch" and "Home".
- **New shared components**: `AppButton` (themed, touch-sized, also used checkable as a segmented control), `PageHeader`, `SectionCard`, `MatchConfigEditor` (shared by game setup and default settings; stateless: values in, `*Edited` signals out), `Keypad`.
- **Checked visually** with an offscreen run, not committed: a temporary harness played a match and captured every page at tablet (1180×800) and phone (390×844) size, in light and dark. It used a throwaway database and settings file, never the real user data.

## Phase 8 — Testing & Polish

- [x] Expand `tests/` further if new testable units emerge — added `test_device_manager` and `test_end_to_end` (see below)
- [x] End-to-end test: fake/mock device input → full game playthrough → stats saved — automated in `test_end_to_end`, and manually via the board simulator in the app
- [ ] Error handling pass: device disconnects mid-game, invalid throws, empty player list, etc. — partly done: invalid hits are rejected with a notice, an empty line-up can't start, a dropped board shows "connection lost – reconnecting…" and auto-reconnects while manual entry keeps working. Still open: anything beyond that, after testing with real hardware
- [x] App icon, window title/metadata cleanup
- [x] Decide packaging/deployment approach — target platforms in priority order (decided 2026-11-13): **macOS, iPad, iPhone, Windows, Android, Linux**; set up one by one, see the tasks below
- [x] macOS: self-contained `.app` (`macdeployqt`) and `.dmg` -- `tools/package_macos.sh`
- [ ] iPad / iPhone (iOS) -- builds (`tools/build_mobile.sh ios`); still to try on a device
- [ ] Windows -- prepared (`tools/package_windows.ps1`), never built yet: needs a Windows PC
- [ ] Android -- builds (`tools/build_mobile.sh android`); still to try on a device
- [ ] Linux -- prepared (`tools/package_linux.sh`), never built yet: try on the Pi

### Implementation notes

- **Board simulator**: `device/SimulatedBoard` is a second transport next to `BluetoothManager`; both implement the new `device/DeviceTransport` interface. `DeviceManager` now takes a list of transports, scans all of them, and connects through whichever one found the device. The simulator advertises as "Dartomat Simulator" (only while `SettingsController.boardSimulatorEnabled`, a developer switch in Settings). It sends the `CAPABILITIES` handshake on connect, encodes everything with `DartomatProtocol`, and delivers it in 20-byte chunks like BLE notifications. It can also simulate going out of range for a while.
- **In the app**: while the simulator is connected, darts entered on the game page go to `DeviceController.simulateHit()` instead of straight to the game, so they take the real device path. Extra buttons "Pull darts" (`TAKEOUT`) and "Drop connection" (5 s out of range) appear.
- **Fix found by the new tests' design**: `DeviceManager` now clears its receive buffer on (re)connect, so half a line from before a drop can't be glued to new data.
- **`test_device_manager`** covers scan, connect plus handshake, dispatch of every message type, line reassembly (split lines, CRLF, several lines per chunk, garbage), the stale-half-line case, reconnect after an out-of-range period, and no reconnect after an explicit disconnect. It takes ~15 s because it waits through real reconnect intervals. Helper: `tests/TestWait.h`.
- **App icon**: the source is `tools/icon/dartomat.svg`, generated by `tools/icon/make_icon_svg.py` (a stylized dartboard on a dark tile following the macOS icon grid). `tools/icon/build_icons.sh` renders every platform format into `app/resources/icons/`: `.icns` (macOS bundle), `.ico` (Windows), and 256/1024 px PNGs (window icon, later iOS/Android). It uses a tiny standalone Qt helper next to it, not part of the app build. To change the icon, edit the script's constants and rerun it.
- **Metadata**: the version lives only in `project(VERSION …)` in `Dartomat_app/CMakeLists.txt`. It feeds the bundle's version strings and `QCoreApplication::applicationVersion()`, which is shown at the bottom of Settings. The Info.plist also has the display name, icon, copyright and App Store category (sports). Windows/Linux get the window icon via `setWindowIcon` from a Qt resource.
- **`test_end_to_end`** plays a whole match through the simulated board, wired like `main.cpp`: an invalid hit, a bounce-out filled in by takeout, hits while pulling darts, a bust, the checkout, takeout not confirming the result, then confirmation and the saved history and stats.
- **iOS and Android builds** (2026-12-22): `tools/build_mobile.sh ios [<team id>]` and `tools/build_mobile.sh android [install]` build into `build-ios/` (an Xcode project) and `build-android/Dartomat.apk`. Toolchain on the Mac: Qt 6.11.1 for iOS and for Android (arm64) with the matching macOS Qt in `~/Qt/6.11.1` (installed with aqtinstall; the Homebrew Qt only builds for macOS), Android SDK in `~/Library/Android/sdk` with NDK 27.2.12479018 (the one Qt 6.11 is built with), platform 36, JDK 17 from Homebrew (`openjdk@17`).
  - iOS: own `app/ios/Info.plist.in` (Bluetooth reason, launch screen, orientations), icon in `app/ios/Assets.xcassets`, iPhone and iPad (`TARGETED_DEVICE_FAMILY 1,2`). Signing via `-DDARTOMAT_IOS_TEAM`. **No simulator**: Qt's iOS libraries contain arm64 only for devices and the simulator only as x86_64, which the iOS 26 simulators no longer run -- test on a real iPhone/iPad.
  - Android: package `org.dartomat.app`, version code from the project version (1.2.3 -> 10203), adaptive launcher icon in `app/android/res`, Bluetooth permissions from Qt's Bluetooth module. The script signs with the Android debug key unless the `QT_ANDROID_KEYSTORE_*` variables name a real one (needed for a store).
  - Icons: `tools/icon/make_icon_svg.py` now also writes `dartomat-ios.svg` (tile filling the square, iOS rounds it itself, no alpha) and `dartomat-android.svg` (board only, inside the adaptive icon's safe zone); `build_icons.sh` renders them into the folders above.
  - `BluetoothManager` asks for the Bluetooth permission (`QBluetoothPermission`) before scanning -- Android 12+ refuses to scan otherwise. Transport errors ("Bluetooth is turned off", "Bluetooth permission denied") now reach Settings (`DeviceController.lastError`); before, they were dropped, and a failed scan never ended.
  - Android's back button/gesture does what the page's back arrow does (`App.goBack()`, from `Main.qml`'s `onClosing`); on the home page it leaves the app. Before, it closed the app from any page.
  - Checked in the Android 16 emulator: starts, keeps clear of status and gesture bar, asks for the Bluetooth permission on the first search, back works. Not checked: real BLE connection to the Pi, the iOS app at all.
- **macOS package** (2026-12-22): `tools/package_macos.sh` builds `build-macos/Dartomat-<version>.dmg` (the app plus a link to /Applications). It uses the official Qt in `~/Qt/6.11.1/macos` (with qtconnectivity added via aqtinstall), not Homebrew's: that one is Apple-Silicon-only and would drag Homebrew libraries into the bundle. The app is universal (arm64 + x86_64), ~150 MB unpacked, ~54 MB as .dmg.
  - `macdeployqt` copies all of Qt's SQL drivers; all but SQLite are deleted again (they need database client libraries that aren't there, which is what its error messages about libpq/libiodbc/libmimerapi are about).
  - Signed ad hoc by default: fine on this Mac, other Macs need right-click > Open the first time. `DARTOMAT_MAC_SIGN_IDENTITY` (Developer ID) and `DARTOMAT_NOTARY_PROFILE` make a version that opens everywhere -- needs a paid Apple developer account.
  - Checked: signature verifies, the app starts from the mounted .dmg and loads only the Qt inside the bundle. Not checked: an Intel Mac, another Mac (Gatekeeper).
- **Windows and Linux packages** (2026-12-22, written without either system at hand -- untested): install rules and CPack settings in `app/Packaging.cmake`.
  - Windows: `tools/package_windows.ps1` (Visual Studio + Qt 6.11.1 msvc2022_64 with Qt Bluetooth) builds, then `cpack` makes `build-windows/packages/Dartomat-<version>-windows-x64.zip` and, if Inno Setup 6 is installed, a Setup .exe. Qt comes along via `qt_generate_deploy_qml_app_script` (windeployqt, without the SQL drivers besides SQLite), the Visual C++ runtime via `InstallRequiredSystemLibraries`. Icon and version details of the .exe from `app/windows/dartomat.rc.in`. Not signed: SmartScreen warns on first start.
  - Linux: `tools/package_linux.sh [install]` makes a .deb (`build-linux/packages/`) that uses the distribution's Qt (needs >= 6.5: Debian 13, Raspberry Pi OS Bookworm+, Ubuntu 24.10+). Installs the program to /usr/bin, `app/linux/org.dartomat.app.desktop` and the icons (256 px PNG, SVG) into the hicolor theme; `main.cpp` sets the desktop file name so Wayland shows that icon. Dependencies: the Qt libraries via dpkg-shlibdeps, the QML modules and the SQLite driver listed by hand, BlueZ recommended. The install layout was checked on the Mac with a stand-in project; the .deb itself can only be made on Linux.

---

## Phase 9 — More Games (requested 2026-12-22, done 2026-12-22)

Eight games instead of X01 only, chosen by the user: **X01** (now with a free starting score and a check-in rule), **Cricket**, **Around the Clock**, **Shanghai**, **Elimination**, **Highscore**, **Killer**, **Splitscore**. The rules are the common published ones (pub rules / Wikipedia, dart-o-mat-3000's game docs for Splitscore and the Around-the-Clock modes); see "Rules as implemented" below.

### Tasks

- [x] Decide which games and their rule options (the user's list)
- [x] Generalize the game core: `core::Game` base class (turns, rounds, legs, sets, draws, undo), X01 as one of its games -- all old X01 tests pass unchanged
- [x] Storage: game type and options per match (schema 2, migrated in place from 1 -- players and games are kept); history shows each game's type and options; statistics: games played/won for every game, averages and checkouts from X01 only
- [x] Game selection when starting a new game (game + its options; the other games remember their last options, X01 starts from the defaults in Settings)
- [x] Game screen per game: Cricket marks table, target and player notes (Killer number and lives, "Not in yet"...), the turn tile shows the target, marks, BUST, HALVED, SHANGHAI!, KILLER!...
- [x] Tests: `test_games` (every game's rules, rounds, draws, undo), plus new cases in `test_game_controller` and `test_storage` (options round-trip, X01-only averages, migration from schema 1)

### Rules as implemented

- **X01**: any starting score 2-9999; straight/double/master **in** (darts before the opening double/treble don't count; a bust in that turn voids the opening too) and **out**. Leaving 1 under double or master out is a bust.
- **Cricket**: 15-20 and bull; single/double/treble = 1/2/3 marks, outer/inner bull 1/2. *Standard*: extra marks on a closed number score while an opponent hasn't closed it; win = everything closed and no one has more points. *Cut-throat*: those points go to every opponent who hasn't closed the number; win = everything closed and no one has fewer points. *No score*: first to close everything. If everyone has closed everything without a winner (possible with 3+ players), the score decides.
- **Around the Clock**: 1-20, then the bull (optional). Modes: any segment, fast (double 2 steps, treble 3; can't skip the bull), singles, doubles or trebles only (bull: inner bull for doubles/trebles, outer bull for singles). First to finish wins.
- **Shanghai**: round n aims at n (7 rounds, 1-20 adjustable); only that number scores. Single + double + treble of it in one turn wins at once; otherwise most points after the last round.
- **Elimination**: count up to exactly the target (101-501, default 301), straight out by default (double/master optional). Going over is a bust (back to the turn's start). Landing exactly on an opponent's score sends them back to 0 (stays so even if the turn later busts).
- **Highscore**: most points after 10 rounds (1-30 adjustable).
- **Killer**: random different numbers 1-20, 3 lives (1-9). Own double -> killer; a killer hitting another's double takes a life, their own double costs them a life. Players without lives are skipped; last one left wins. At least 2 players.
- **Splitscore**: start with 40; targets 15, 16, any double (bullseye counts), 17, 18, any treble, 19, 20, bull. Hits on the target add their points; a turn without a hit halves the score (rounded down). Most points after the bull round.
- Round games (Shanghai, Highscore, Splitscore) with a tie after the last round: the leg is a **draw** -- nobody gets it, and the next leg is played (starting player rotates).
- Every game can be played over legs and sets (default: one leg; X01 keeps its own defaults).

### Implementation notes

- `core/game/Game.{h,cpp}`: the base. A game implements `onLegStart()`, `applyDart()`, optionally `onTurnStart()`/`onTurnComplete()`, and keeps its own state in one value (`GameWithRules<Rules>`), so undo is a snapshot of the common state plus that value per dart. Turn-end effects (halving, last round) run when the turn becomes complete, inside the dart that completes it -- so undoing that dart undoes them.
- `core/game/Games.h` + one `.cpp` per game; `createGame(type)`. `GameEngine` stays as an alias of `X01Game`.
- `GameController`: `startMatch(playerIds, gameType, options)` (old `startGame(...)` = X01), `rematch()`, properties `gameType`, `gameOptions`, `round`/`roundLimit`, `targetText`, `turnNote`, `cricketMarks`, `lastLegDrawn`; players carry `scoreText`, `detail`, `out`. The leg winner comes from the game (it isn't always the thrower).
- QML: `GameOptionsEditor` (replaces `MatchConfigEditor`, also used for the X01 defaults in Settings), `CricketBoard`, game texts in `Theme` (`gameTypeName`, `gameRules`, `gameDescription`, `defaultGameOptions`).


### Per-game statistics (done 2026-12-22)

- [x] `storage/GameStatistics`: figures per game type, computed by replaying every saved game through its rules (`createGame` + the stored throws, legs and turns exactly as played, busts count 0). Works for games saved before this existed -- nothing new is stored. A game whose throws don't fit the replay counts as played (and its darts), but adds no replay-based figures. Killer isn't replayed (its numbers are random and not stored): doubles hit rate from the darts alone.
- [x] Figures: **X01** 3-dart average, first 9 average, checkout rate, highest checkout, best leg (darts), 180s / 140+ / 100+. **Cricket** marks per round, best round, 5+ mark rounds, legs won. **Around the Clock** hit rate, best leg, darts per leg won, legs won. **Shanghai** points per round, best round, best game, Shanghais. **Elimination** 3-dart average and highest turn (own points; a bust counts 0, knock-backs by others don't count). **Highscore** points per round, best round, best game, 180s. **Killer** doubles hit. **Splitscore** hit rate, best and average score, times halved.
- [x] Statistics page: per player games won, win rate, darts thrown, most played game, then one block per game type played
- [x] `tests/test_game_statistics.cpp`: every game type, busts, only the requested type, a broken game, round trip through the database
---

## Change requests 2026-12-23 (after testing on Linux)

- [x] Live 3-dart averages in X01, for the current leg and the whole match, next to each player's name and score and under the current player's score (`X01Game::getLegAverage/getMatchAverage`, kept in the rules state so undo works; a bust counts 0, its darts count; "–" before the first dart)
- [x] Bull-off before the match (switch on the players page, remembered): everybody throws one dart at the bull in line-up order; bullseye beats outer bull beats any other field; outside the bull the distance from the centre decides (from the detection's `HIT` or a tap on the drawn board, mapped to real-board mm); same bull ring, or no distance (keypad), is a tie: the tied throw again in reverse order. "Starts" next to a name decides by hand. The winner starts, the others follow by how close they came (~~round the table~~ changed 2026-12-27: the loser of a rethrow plays before those who were out in an earlier round; equals keep line-up order); a rematch bulls off again. Takeouts and Next are ignored meanwhile, Undo works (`core::BullOff`, `GameController::startBullOff`)
- [x] Detection: no more "dart fell out", steadier takeout -- see the detection plan
- [x] Correct a single dart: tap one of the turn's darts (pencil mark), pick the right field on a keypad; only that dart changes, the darts after it are thrown again as they were (a correction that busts drops them). `GameController::correctDart()`; works until the turn is passed on
- [x] Darts the board isn't sure about (`ERROR 7`, may be the neighbouring field) are marked on their tile ("unsure – check?", yellow border) until corrected or the turn ends, instead of a short toast (requested 2026-12-24). `GameController::markLastBoardDartUncertain()`, flag `uncertain` on `RecordedThrow` (not stored); the toast stays for the bull-off
- [x] Board accuracy on the statistics page: share of darts the board recognized right, over all saved games. Every saved dart has a source (schema 3, `throws.source`, migrated in place from 1 and 2): `Board` (detected and kept), `Corrected` (changed, or entered by hand while a real board -- not the simulator -- was connected; misses entered by hand don't count, they are mostly bounce-outs), `Manual` (no board), `Unknown` (saved before). Accuracy = Board / (Board + Corrected); unsaved (abandoned) games don't count
- [x] One desktop variant: the detection with cameras on the computer is part of every Mac/Windows/Linux app, switched on in the settings ("Detect darts with cameras on this computer", off by default); see the detection plan

## Phase 10 — Local Tournaments (requested 2026-12-23, done 2026-12-23)

Offline tournaments on one device; the online ideas (player cards, XP, achievements, seasons) wait for the online mode, to be discussed next. The Offline/Online switch on the home page was removed again (2026-12-30, the user: concentrating on a stable offline version first); the online mode is postponed.

- [x] Formats (`core::Tournament`, `core/tournament/`):
  - **Knockout**: single elimination, standard seeding (1 v 8, 4 v 5, 2 v 7, 3 v 6); a field that isn't a power of two gives the top seeds a bye. 3-64 players
  - **League**: round robin (circle method), everybody once, nobody twice on a matchday. 3-64 players
  - **Groups + knockout**: groups drawn in snake order by seed (each group at least 3), round robin, the best N of each group go to a knockout; group winners first, so a winner meets another group's runner-up. At least 6 players
  - Tables: 2 points per win; level on points, the leg difference, then legs won, then their match, then the seed. Every match has a winner (games played to a won match, drawn legs are replayed by the game itself)
- [x] Every match is a normal game of the tournament's game and options, played on the game page (bull-off if switched on) and saved like any other game, so it counts in the statistics. The result (winner, legs -- sets if more than one) is taken over when the game is saved (`TournamentController`, connected to `GameController::matchSaved`); any other game started in between (a rematch, a new game) isn't taken over
- [x] Storage (schema 4, migrated in place from 1-3): `tournaments` (name, format, groups, game config), `tournament_players` (seed order), `tournament_results` (in the order recorded). The schedule isn't stored: it is rebuilt from the player count, the settings and the replayed results
- [x] UI: "Tournaments" on the home page; list with progress and winners plus a hall of fame (titles per player); new tournament (name, format, groups, random draw or seeded in the order picked, game and options); tournament page with up next (Play), all matches, group tables (qualifying places marked) and the bracket (with byes and connecting lines); the winner glows green. After a tournament match the game page leads back to the tournament instead of offering a rematch. Deleting a tournament keeps its games
- [x] Tests: `test_tournament` (schedules, byes, advancing, tie-breaks, refused setups, rebuild by replay), `test_tournament_controller` (whole tournaments played through the real `GameController`, other games in between, reload), `test_storage` (round trip, migration from 3)

## Phase 11 — Offline extras (requested 2026-12-30, done 2026-12-30)

From the list of offline improvements the user picked: a diagnostics export, training games, sound with an English caller, statistics over time with small charts.

- [x] **Diagnostics export** (Settings > Diagnostics, desktop only): "Save diagnostics file" packs the camera detection's logs (`detection.log*`) and the pictures of darts it didn't recognize (`unclear/`) from the app's data folder into `Dartomat-diagnostics-<date>.zip` in Downloads (the data folder if there is none), plus `info.txt` (app, system, Qt, board, chosen cameras, sound). Players, games and the database aren't included. Written in a background thread through `.part` + rename; files the detection deletes meanwhile are left out and counted. "Show in folder" opens it. A Pi keeps its own pictures (`~/.local/share/dartomat/unclear` there). `DiagnosticsController`; `core::ZipWriter` writes plain stored ZIPs (CRC-32, UTF-8 names, no ZIP64), because Qt's ZIP writer is private API (an extra Ubuntu package); checked with unzip, Python and macOS ditto
- [x] **Training games** (game types 8 and 9, appended):
  - **Bob's 27** (official rules): start 27; round n aims at Dn (round 21: the bull, 50); each hit adds the double's points, a turn without a hit takes them away; at 0 or below you're out. Highest score wins; out players keep their last score
  - **121 Checkout**: check out the target in 9 darts (3 turns) on a double; made it: target + 1, missed: target - 1 but never below 121; X01 bust rules; the most checkouts win, then the highest target checked out. Option: turns (3-99, default 30)
  - Doubles practice is Around the Clock "doubles only"; the 99-dart scoring practice is Highscore with 33 rounds (the limit was raised to 33)
- [x] **Sound and caller** (`SoundController`): synthesized sounds (`tools/make_sounds.py`, 22 kHz WAVs: hit, miss, bust, checkout, maximum, win, takeout) for every dart, the bust (and HALVED/OUT/MISSED), a checkout, 180, the win and the takeout; an English caller (system voice, British if there is one) calls every dart ("Treble twenty", "Bullseye"), the X01 turn's score ("One hundred and eighty!"), "Alice, you require forty" before a finish (2-170 except the bogey numbers, double out), "Game shot[, and the match]!", "Bust", "Checkout!", "Game on!". Darts filled in as misses by Next aren't called. Settings: effects, calling darts, calling scores, volume, test. Qt Multimedia and Qt TextToSpeech are optional: missing -- or of another version than the rest of Qt, which crashes on start (Homebrew on the dev Mac: qtbase 6.12.1 next to qtspeech 6.11.1) -- the app is built silent. The dev build (`build/`, also VS Code via `.vscode/settings.json`) therefore uses the official Qt in `~/Qt/6.11.1/macos` (2026-12-30, the user heard no caller in the silent Homebrew build). Qt's "mock" speech engine is never picked. Linux needs `qt6-speech-speechd-plugin` and speech-dispatcher for the voice (Recommends of the .deb); the macOS DMG includes the FFmpeg backend (+20 MB)
- [x] **Statistics over time**: per player and game a line chart of the main value over the last 30 games (X01 average, Bob's 27 doubles hit, 121 success rate, ...) with low/high, and a bar chart of the darts by number (1-20, bull, miss, the most hit marked); X01 also shows the favourite double. Plain QML (Canvas and bars), no Qt Graphs
- [x] Tests: `test_games` (Bob's 27, 121), `test_game_statistics` (both, trend, hits, favourite double), `test_caller`, `test_sound_controller` (what is played and said through the real `GameController`), `test_zip_writer`, `test_diagnostics`

---

## Notes

- Keep Core Qt-free — if a Core class starts wanting Qt (signals/slots, containers), that logic belongs in a controller instead.
- Add new dependencies only at the phase that actually needs them (Bluetooth in Phase 4, a DB library in Phase 5) — don't pull them in early.
- Follow the existing conventions: `.h` headers, camelCase variables, `m`-prefixed members, `#ifndef` include guards.