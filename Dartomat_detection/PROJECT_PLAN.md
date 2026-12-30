# Dartomat Detection — Project Plan

Automatic dart detection for steel-tip boards. Cameras watch the board,
the software works out where each dart landed and sends it to the
Dartomat app as a scoring board would: `HIT`, `TAKEOUT`, … over Bluetooth
LE. The protocol is in `../Dartomat_common/protocol/` (shared with the
app) and described in the app's `PROJECT_PLAN.md`, Phase 3.

Status: **Phases 0 to 3 done, Phase 4 works live on the Pi (accuracy to be measured with more darts), Phases 5 and 6 implemented and working between Pi and Mac, some cases still to be tried live.** All decisions are settled;
the phases are worked through in order. Check items off as you go.

**Current focus**: the Raspberry Pi is the detection unit; every other
device (Mac, iPad, iPhone, Windows, Android, Linux) runs the app as the
display. Later, on a Mac/Windows/Linux computer, the app can also run the
detection itself, all on one device (see "Two ways to run" and Phase 9).

---

## Decisions (locked in 2026-12-09)

- **Language**: C++.
- **Detection principle** (corrected 2026-12-21 after the first recording): three cameras, about 120° apart, look at the board at an angle from the front. Each one sees the whole board face, so one camera is enough for a rough position. The end of a dart that is visible isn't exactly on the board's surface, though, which shifts it by up to 10 mm along the viewing direction (measured 2026-12-21). Accurate positions therefore come from the lines of sight of at least two cameras, which needs each camera's full position in space, not just a mapping of the board (homography).
- **Cameras**: standard USB webcams (UVC). They work the same on the Pi, macOS, Windows and Linux, so development and testing can happen on a laptop too.
- **Target hardware**: Raspberry Pi 5 first. Afterwards, measure whether weaker models (Pi 4, possibly Pi 3 / Zero 2) are enough, and with what settings.
- **Platforms**: the detection runs on the Raspberry Pi (Raspberry Pi OS 64-bit). Running it on macOS/Windows/Linux PCs is deferred; for development, the platform-independent core, the unit tests and recording replay should still build on the Mac (no BLE there needed).
- **Link to the app**: Bluetooth LE only. The detection acts as a BLE *peripheral* with the Nordic UART Service and speaks the existing Dartomat line protocol, so the app connects to it exactly like to a board and needs no changes.
- **Two ways to run** (decided 2026-12-09): the detection is a *library* with two hosts.
  - **Pi mode**: a headless service `dartomat-detector` on the Pi uses the library and sends events over BLE. The app runs on any other device as the display.
  - **All-in-one mode** (later, Phase 9): the app on Mac/Windows/Linux links the library directly and offers it as a third transport (`LocalDetection`) next to Bluetooth and the simulator. It produces the same protocol lines, so game logic and UI stay unchanged. No BLE involved, so the same-machine and Windows-peripheral limits don't apply. Built only with a CMake option (`DARTOMAT_WITH_LOCAL_DETECTION`); iOS/Android never include it.

## Repository layout

```
Dartomat/
├── CMakeLists.txt          top-level build; options choose the parts per machine
├── Dartomat_common/        Qt-free code shared by app and detection
│   ├── board/              Ring, BoardGeometry (sector order, ring radii in mm, position → sector/ring)
│   ├── protocol/           DartomatProtocol, DeviceMessage, DeviceCapabilities
│   └── tests/
├── Dartomat_app/           the app (display)
└── Dartomat_detection/     the detection
    ├── detection/          noticing changes, finding the dart, following the board
    ├── vision/             OpenCV: camera capture, recording/replay, detection pipeline, game events
    ├── bluetooth/          link to the app: BLE peripheral, handshake, heartbeat
    ├── config/             settings (struct + JSON file)
    ├── logging/            log to console and file
    ├── recording/          saving and replaying camera pictures
    ├── host/               what the command-line programs share
    ├── detector/           the program for the Pi
    ├── calibration/        automatic calibration: camera model, finding the board, reading the number ring
    ├── setup/              Pi install and camera check scripts
    ├── tools/              small standalone helpers (e.g. ble_check)
    └── tests/
```

`calibration/`, `detection/`, `vision/`, `recording/`, `logging/` and the settings struct form the library `DartomatDetection`; reading the JSON file is a separate small library (`DartomatDetectionConfig`, Qt Core), and so is `bluetooth/` (`DartomatDetectionBluetooth`); `detector/` and later the app are its hosts. Include paths are relative to each project's folder (`"protocol/…"`, `"vision/…"`), so **top-level folder names must be unique across the three projects** (the app already uses `core/`, `device/`, `storage/`, `app/`).

Pi build: `cmake -S . -B build -DDARTOMAT_BUILD_APP=OFF -DDARTOMAT_BUILD_DETECTION=ON`.

## Technology decisions (confirmed 2026-12-09)

- [x] **D1 – Image processing library**: **OpenCV 4** (capture via `videoio`, `imgproc`, `calib3d`). It's the standard, available everywhere (apt on the Pi, Homebrew on macOS, vcpkg on Windows) and well optimized for ARM.
- [x] **D2 – BLE peripheral + event loop**: **Qt 6 (Core + Bluetooth)**, the same stack as the app. `QLowEnergyController::createPeripheral` works on Linux/BlueZ (the Pi) and macOS, and Qt supplies the event loop, timers and settings. The alternative is direct BlueZ/D-Bus code, which is Linux-only and much more work.
- [x] **D3 – Sharing the protocol code with the app**: done 2026-12-09. The protocol (`DartomatProtocol`, `DeviceMessage`, `DeviceCapabilities`) and the `Ring` type live in `../Dartomat_common/` (library `DartomatCommon`, namespace `dartomat::common`), used by both projects. The app keeps `core::Ring` as an alias.
- [x] **D4 – Number of cameras**: **Design for 3, run with 2.** Two cameras are the minimum for a position. A third resolves cases where one camera's view is blocked by darts already in the board, and improves accuracy.
- [x] **D5 – Detection algorithm**: **Classical image processing first** (difference to the board image before the throw → dart outline → tip → triangulation). It's explainable, needs no training data and runs on weak hardware. A learned model (e.g. keypoint detection via ONNX Runtime / OpenCV DNN) stays an option for later, only if accuracy isn't good enough.
- [x] **D6 – Calibration UI**: calibration needs camera images and someone marking or confirming board points. Options:
  (a) a small desktop calibration tool in this project (Qt Widgets/QML) that also runs on the Pi with a screen or over a remote desktop,
  (b) the Pi serves a small web page for calibration,
  (c) the Dartomat app does it, which needs images over BLE and is too slow for BLE.
  **Chosen: (a), replaced on 2026-12-21**: the user wants no manual calibration at all. The detection calibrates itself at every start, including where the 20 is; `--check` saves control pictures. No tool needed.
- [x] **D7 – Windows and BLE peripheral**: no longer relevant. On computers the detection runs inside the app (all-in-one mode), so no computer has to act as a BLE peripheral.
- [x] **D8 – Dependencies per platform**: System packages on the Pi/Linux (apt), Homebrew on macOS, vcpkg on Windows; CMake finds them all the same way. Build natively on the Pi; no cross-compiling at first.

## Known constraints

- **Same machine**: a computer can't connect to its own BLE peripheral. That's why all-in-one mode uses the in-process `LocalDetection` transport instead of BLE.
- **Lighting** strongly affects image processing. A ring light around the board (even, shadow-free) is practically required. It's planned in as part of the hardware.
- **USB bandwidth**: several webcams on one USB controller can hit bandwidth limits. Mitigation: lower resolution/frame rate, MJPEG mode, spread over ports. The Pi 5's USB ports have separate controllers.
- **Autodarts on the same Pi**: a camera can only be streamed by one program at a time. If Autodarts runs on this Pi, stop it before starting our detection.
- **USB webcams aren't hardware-synchronized.** That's acceptable: positions are evaluated only once the dart has come to rest (several still frames), not during flight.

---

## Phase 0 — Hardware & Setup

Tools for this phase (in this folder):
- `setup/install_pi.sh` — installs build tools, Qt 6 (Core + Bluetooth), OpenCV, v4l-utils, BlueZ on the Pi
- `setup/check_cameras.sh` — lists formats, frame rates and manual controls of every connected webcam
- `setup/test_capture.sh` — streams all USB webcams at the same time, reports the frame rate of each and saves one picture per camera
- `tools/ble_check/` → `dartomat-ble-check` — advertises like a Dartomat board; protocol lines typed on the console (`t20`, `takeout`, …) arrive in the app

**Webcam requirements** (darts are evaluated at rest, so high frame rates or global shutter aren't needed):
- UVC (driverless), MJPEG at ≥ 1280×720 and ≥ 30 fps
- Auto exposure and auto white balance can be switched off; manual exposure value settable
- Fixed focus or manual focus (autofocus must be switchable off), sharp at ~20–40 cm
- Wide angle, roughly 90–110° horizontal, so the whole board edge is in view from close to the surface; low distortion preferred (distortion is calibrated out, but less is easier)
- Small housing that mounts rigidly (screw thread or flat back); identical model for all cameras
- Buy one first and check it with `check_cameras.sh` before buying the rest

- [x] Choose the webcams per the requirements above; check with `check_cameras.sh` — 3× HBVCAM USB Camera, checked 2026-12-21: MJPEG 1280×720 at 30 fps (their largest size, checked again 2026-12-22), manual exposure and white balance, no focus control (fixed or lens ring)
- [x] All three cameras at once, pictures usable — not measured with `setup/test_capture.sh`; accepted 2026-12-21 because the same setup already works very well with Autodarts
- [x] Mounting: camera positions/angles around the board (approx. 120° apart for 3 cameras), close to the board surface, rigidly fixed
- [x] Lighting: in place as part of the setup proven with Autodarts
- [x] Set up the Raspberry Pi 5: Raspberry Pi OS 64-bit (trixie), `setup/install_pi.sh`
- [x] BLE check tool `dartomat-ble-check` (builds on macOS; Linux peripheral via BlueZ D-Bus, BlueZ ≥ 5.56)
- [x] Run `dartomat-ble-check` on the Pi: the app (macOS) finds "Dartomat Board", connects, and typed hits arrive in a game — confirmed 2026-12-21
- [x] Settle the open decisions D1–D8

## Phase 1 — Project Skeleton

- [x] CMake project per the repository layout: library `DartomatDetection`, executable `dartomat-detector`, option `DARTOMAT_BUILD_DETECTION` in the top-level `CMakeLists.txt`. OpenCV is linked from Phase 2 on
- [x] Shared protocol library per D3 (incl. adapting the app's build) — done 2026-12-09
- [x] Keep the library free of BLE, Qt and app specifics: `DartDetector` emits `DeviceMessage`s, the host decides where they go
- [x] Configuration file: JSON (Qt Core), `--init-config` finds the cameras by USB port and writes it. Detection thresholds join in the phases that introduce them
- [x] Logging: levels, console and file, size-limited
- [x] Unit-test setup (same plain-CTest style as the app)
- [x] Build instructions (`README.md`); builds and passes its tests on the Mac
- [x] Build on the Pi, tests pass, `--init-config` finds all three cameras and `--check` passes — confirmed 2026-12-21

## Phase 2 — Camera Capture

- [x] Camera interface (`CameraSource`) with an OpenCV/V4L2 implementation (`LiveCamera`, Linux only so far). Frames stay JPEG-compressed until somebody needs the pixels
- [x] Several cameras in parallel (`CameraGroup`, one thread per camera), with the driver's timestamp per frame; a lost camera is reported (`ERROR 2`) and reopened
- [x] Fix camera settings (manual exposure and white balance; the cameras have no focus control)
- [x] Identify cameras stably across reboots/replugging: by `/dev/v4l/by-path` (= the USB port; the three cameras are identical, and `/dev/v4l/by-id` lists only one of them)
- [x] **Recording & replay**: `dartomat-record` saves all cameras plus what was really hit; `dartomat-detector --replay` plays it back like live cameras
- [x] On the Pi: all three cameras at once at 1280×720 and 30.0 fps — shown by the first recording (80 s), 2026-12-21
- [x] First recording with real darts (S20, T9, S17, takeout), replayed on the Mac, 2026-12-21. About 240 MB per minute
- [x] Exposure: 1000, chosen 2026-12-21 from a series (166, 333, 600, 1000, 2000). 166 is far too dark; at 2000 7–14 % of the board area is washed out white. All values run at 30 fps

## Phase 3 — Calibration

Requirement (2026-12-21): fully automatic at every start; the user aligns and marks nothing.

- [x] Board geometry (`Dartomat_common/board/BoardGeometry`): sector order, ring radii of a standard steel board (mm), position → sector/ring (independent of the app's deliberately enlarged on-screen board)
- [x] Camera model per camera: position in space, focal length and lens distortion, all from one picture of the board. The rings and wires are the target (over 800 measured places), so no checkerboard and no reference darts
- [x] Find the 20 by reading the number ring. All 20 numbers are compared together with plain drawn digits, so it should work with other makes, too (tested with our Winmau Blade 6 only)
- [x] Automatic: runs in the background after the start, keeps trying until every camera has worked, runs again for a camera that was lost and came back. Not saved, since it takes a fraction of a second
- [x] Reject bad results: too few edges, not visible all around the board, error too large, or numbers not readable. Then `ERROR 3` after five failed attempts
- [x] Control pictures and the remaining error with `--check`
- [x] Tested with 30 pictures (all three cameras, exposures 166 to 2000, with and without darts): all calibrated, remaining error 0.35–0.7 mm. The lines of sight to three darts, read off by eye, meet within 3 mm
- [x] Confirmed on the Pi 2026-12-21: all three cameras calibrate themselves with darts in the board, the control pictures are right (the time needed on the Pi is measured in Phase 7)

## Phase 4 — Detection Pipeline

- [x] Reference image per camera ("board as it is now", averaged over five frames) and updating it after every detected dart
- [x] Movement detection at a quarter of the picture size: something moves → wait until all cameras are at rest for 250 ms (`BoardWatcher`)
- [x] Separate the dart in each camera image (difference to the reference, relative to the brightness)
- [x] Find the dart's axis in each camera, without its flight. The tip isn't needed, it is often invisible
- [x] Combine the cameras in space: the planes through their axes meet in the dart's axis, which leads to the entry point (`DartFinder`). If the three don't agree, the best plausible pair counts; if there is none, nothing is reported
- [x] Position → sector/ring → `HIT <sector> <RING>`. Instead of a confidence value, the log shows the distance to the nearest wire and how well the cameras agree
- [x] Automatic evaluation of recordings (`dartomat-evaluate`), taken forward from Phase 7
- [x] Unit tests with recorded pictures: two rounds, two cameras only, a hand, damaged pictures, a dart that falls out, changing light
- [x] Result 2026-12-21: all 12 darts and 3 takeouts of both recordings right, nothing invented, a dart that bounced off ignored. With good exposure the three cameras agree within 0.1–1.0 mm. With only two cameras 41 of 45 right (one wrong, three not recognized); the weak spot is a dart on the line between them
- [x] Live on the Pi: the user threw darts and noticed no errors, 2026-12-21
- [x] Time from dart to message on the Pi 5: 0.63–0.70 s after the dart came to rest (20 darts, 2026-12-21), of which 0.25 s is the deliberate wait. About 0.4 s on the Mac
- [x] Keep the pictures of what wasn't recognized (`~/.local/share/dartomat/unclear/`)
- [x] Live test 2026-12-24 (laptop with the cameras): darts in D10 and D2 vanished without a word, and the next darts and takeouts went wrong. Found in the code: (1) a dart close to the edge shows only its tip on the board from some cameras (45–80 pixels); if it wasn't recognized and every camera saw less than 150 pixels change on the board, it was taken for "something in the room behind the board" and accepted silently -- and as the first dart of a turn even into the picture of the empty board. Now a change that touches the board (≥ 30 pixels on it, ≥ 400 on and around it) is reported as "dart not recognized", and something in the room never changes the empty board. (2) A dart that wasn't recognized was only given up on after 3 s at rest; the next dart came sooner, the two were compared together, one was reported and the other vanished. Now a dart-sized change nobody understood is reported as soon as something moves again (not while darts are being pulled). Tests reproduce both with the old code
- [x] Darts close to a camera (2026-12-24): the saved unclear cases of 2026-12-21 showed 11 darts that weren't recognized because the camera they were next to saw 14000–19400 changed pixels on the board -- over the limit for one dart (14000), so the whole dart was given up, after 3 s as "disturbed", and that camera even forgot the empty board. Now one camera may see up to 28000 (`kMaxNearDartPixels`); it is left out and the other two find the dart. All 11 are found again (`testDartCloseToACamera` with two of them; fails with the old code). Only two cameras then, so their agreement can't be checked
- [x] Takeout review (2026-12-27, the user: takeouts unreliable, darts often not recognized). Found: pulling all darts at once with the board looking slightly different afterwards (holes, a moved wire, light) -- the empty check allows only 150 changed pixels per camera -- never gave a takeout: three darts gone at once can't be recognized as one dart, so after 3 s they counted as "several pulled" and only 2 were taken off the count; with 1 left the 2 s pause rule never applied. The board stayed "being pulled", and the next turn's darts were compared without knowing the other darts, an unrecognized one could even count as pulled. Now each dart of a turn (recognized or not) is remembered as where it changed the pictures; once every one of them looks like the empty board again (at most 30 % still different, in every camera that saw it with 300+ pixels) and nothing new appeared elsewhere (500+ pixels in two cameras), that is the takeout, at the first rest. While pulling, something new where no dart of the turn was is the next dart, not part of pulling. `testAllPulledAtOnce` fails with the old code
- [x] No takeout any more, darts still recognized (2026-12-29, the user). Found: when the board stays a little changed somewhere after pulling (a spot of about 800 pixels: a bit of a flight, the number ring moved, a shadow), three darts pulled together still counted as two, so one seemed left; the board never looked empty again (that spot) and "nothing new elsewhere" never held, so the turn never ended -- for good, as the empty board is only learned at a takeout. Now, after pulling, a pause of 2 s also ends the turn when every remembered dart of it looks gone, whatever else changed; checked once per pause. A dart of the turn left in still keeps it going. `testStainAfterPulling` fails with the old code
- [ ] Find out why 1 of the 21 darts of the first live test wasn't recognized (21:01:30, third dart next to S19 and S3); needs the pictures of such a case. Possibly solved by the change of line candidates in Phase 5
- [x] Third recording, 2026-12-21 22:20: 9 more darts and 3 takeouts, all right. All recordings together: 21 darts and 6 takeouts, none wrong, missed or invented
- [ ] More recordings, above all doubles, trebles, close to wires and close to each other: even without a mistake 21 darts only show that the error rate is most likely below 14 %; about 100 are needed for 3 %
- Note: with only two cameras 75 of 81 right in these recordings (80 since the finer lens model, see Phase 7). In the third one both mistakes came from cameras 2 and 3 alone (5–7 mm off towards the 6); without camera 2 or 3 it was all right

## Phase 5 — Game Events

- [x] Count the darts in the board (log only; the app counts the darts of a turn itself)
- [x] Takeout detection: board looks empty again → `TAKEOUT`, new reference image (done with Phase 4). Also if the board was never seen empty in this light, or there were darts in it at the start
- [x] A dart that is removed isn't reported as a hit. ~~If the others stay in for 5 s or the next dart is thrown, it fell out → `ERROR 5`~~ Changed 2026-12-23 at the user's request: there is no "fell out" any more -- pulled darts were often taken for it. Every removal counts as pulling the darts: ~~`TAKEOUT` once the board is empty, after 4 s at rest, or before the next dart, whichever comes first (and only once)~~ Changed 2026-12-24 at the user's request ("a takeout only when the board is empty again"): `TAKEOUT` only once the board is empty. Darts left in it, a pause or the next dart don't end the turn (that is "Next" in the app). Empty means: like the board as last seen empty, or -- if there were darts in it then -- what differs is mostly gone rather than added; only if the empty board isn't known at all (every camera calibrated anew with darts in it) the dart count and a 4 s pause decide. ~~A "removal" that leaves more in the board than before is a dart that touched another one on arrival: reported as "dart not recognized"~~ Dropped the same day: pulling a dart often moves its neighbours, so real removals were reported as "dart not recognized"; and since only the empty board ends a turn, a mistaken removal does no harm. While darts are being pulled -- however slowly, until the board is empty or the next dart arrives -- unclear changes that look like darts gone count as more darts pulled instead of "dart not recognized" (something that appeared is a dart, so it is reported). Later the same day, after the user saw takeouts missing near a checkout: once all counted darts are out and nothing moves for 4 s (2 s since 2026-12-24, at the user's request), the board counts as empty even if it doesn't look quite like before (a wire or the number ring moved while pulling, the light changed during the leg); a dart near the edge changes only 45–80 pixels on the board from some cameras, the board counts as empty below 150 per camera. `ERROR 5` is no longer sent.
- [x] `HIT` carries the dart's distance from the centre in mm as an optional third field (`HIT 25 OUTER_BULL 8.4`), for the app's bull-off; older apps ignore it (2026-12-23)
- [x] Something of a dart's size that isn't recognized as one → `ERROR 4`, the player enters it in the app
- [x] Bounce-out: reports nothing (the app counts it as a miss on "Next"/takeout). A dart stuck outside the double ring is reported as `HIT 0 MISS`
- [x] Too dark for 3 s → `ERROR 6`; it goes on by itself when there is light again. Nothing is calibrated in the dark, and lasting problems (`PROBLEM` … `READY`) stay visible in the app until they are solved
- [x] Flickering light isn't taken for movement. Before, a lamp that flickers by 6 % kept the detection waiting forever without a message; probably the reason why no darts were detected after switching on the light in the live test on 2026-12-21. A picture that doesn't come to rest for 15 s is now reported (`PROBLEM 8`)
- [x] Low confidence: the cameras disagree by more than 1 mm and by more than the distance to the wire → `HIT` followed by `ERROR 7`
- [x] Notice a camera that was moved: after each takeout and whenever the view changes a lot, the calibration is checked in the background and replaced if it is off by more than 2.5 pixels (two calibrations of the same view differ by up to 1). The other cameras carry on
- [x] Ignore disturbances: light that changes everywhere alike is evened out, a slow change is followed; somebody in front of the board is waited for, and afterwards it goes on where it was
- [x] Several candidates for the dart's line per camera, chosen by whether three cameras confirm each other. A black barrel in front of a black bed was only recognized by luck before
- [ ] Try all of this live on the Pi. Darkness is confirmed (2026-12-21); still open: a dart that falls out, a dart that isn't recognized, a moved camera

Codes of the `ERROR` messages: see `DetectorError` in `vision/DartDetector.h`. The app shows their text.

## Phase 6 — Bluetooth LE Link to the App

- [x] BLE peripheral with the Nordic UART Service (`bluetooth/BlePeripheral`, taken over from the check tool of Phase 0)
- [x] Advertising under a recognizable name (`boardName`, "Dartomat Board" by default)
- [x] Send `CAPABILITIES` on connect, `HEARTBEAT` every 5 s, `HIT`/`TAKEOUT`/`ERROR` on events (`bluetooth/AppLink`). An app that connects is also told about cameras that don't work
- [x] Respect the notification size (20 bytes by default): split lines into chunks, as the app's simulator already does
- [x] Handle disconnects: keep running, accept a new connection; keep trying if Bluetooth isn't available
- Note: Qt's BlueZ backend reports a client only once it reads or writes, not when it enables notifications, and it signals this only via `stateChanged`, never `connected()`. The app therefore sends `HEARTBEAT` right after connecting; the service answers with `CAPABILITIES`.
- [ ] End-to-end test against the real Dartomat app on each display platform (Pi ↔ Mac, iPad, iPhone, Windows, Android, Linux). Pi ↔ Mac works: darts and the "too dark" banner arrive, confirmed 2026-12-21; the others are open

## Phase 7 — Accuracy & Performance

- [x] Finer lens model (2026-12-21): off-centre lens axis, a second radial and two tangential terms, held back by what is usual for a lens. The simple model was off by up to 3.5 mm at the edge of the board, always in the same places. That turned a double 9 into a miss in the live test at 22:35; with the new model the same measurement lands 0.4 mm inside the double, and the miss and the double 14 next to it stay what they were
- [x] Result with all recordings: still 21 darts and 6 takeouts right, the three cameras now agree within 0.23 mm on average (before 0.40). With only two cameras 80 of 81 right (before 75)
- [x] Score by the round wires (2026-12-21): the calibration is fitted to the coloured rings, but the wires around them are about 1 mm farther out (or in), on every camera and in every picture alike. Darts just inside the outer double wire were therefore reported as misses (four of them in the live test at 22:52–22:54, D16 and D7). Each calibration now measures the round wires, and a dart's position is converted so that the wires are the borders. The inner bull is too small to measure; its wire is taken to be as far off as the outer bull's
- [x] Keep the pictures of darts less than 3 mm from a wire, too, so mistakes like this one can be looked into
- [x] Test with known answers (2026-12-21 23:28–23:33): one dart just outside the double, one just inside, all the way round. Live 40 of 46 right; the pictures of 45 of them now serve as a check of changes (offline 40 of 45 before the next point)
- [x] A camera that sees the new dart mostly in front of or behind one that was there before is left out if the other two suffice (offline 41 of 45). Tried without success: removing the old dart from the picture, weighting cameras by how clearly they see the line, choosing lines by how well the cameras agree
- Tried 2026-12-21 without success: measuring the line across barrel and shaft on the difference of the pictures (sub-pixel) instead of the change mask. The cameras then agreed worse in almost every case (shadows and the background shift the middle); offline 38-40 of 45 instead of 41
- [ ] Remaining mistakes of that test: the edge of a flight taken for the axis (a dart low on the board, its flight large in front of a camera), two flights merging into one, and 1.5-2 mm of plain inaccuracy. Next: find the axis from barrel and shaft only, and measure it on the picture's edges instead of the change mask
- [ ] Recorded test dataset (via Phase 2 replay) with known correct values (actual sector/ring per dart)
- [ ] Extend the automatic evaluation: hit rate overall, by sector/ring, typical errors (neighboring sector, wrong ring)
- [ ] Measure latency (dart at rest → `HIT` sent) and CPU/RAM on the Pi 5
- [x] `dartomat-benchmark <recording>...` (2026-12-24): replays recordings through the detection and measures watching per frame, evaluating a dart/takeout, calibrating, peak memory; judges whether the computer keeps up (watching under 60 % of a core good, under 90 % tight; dart at rest → message under 0.6 s good, under 1 s tight). On a Pi 5 it also estimates a Pi 4 (2.5–3× slower) and a Pi Zero 2 W (5–7× slower) -- rough factors from common benchmarks. Mac (M-series), both annotated recordings: watching 0.9 ms per frame (8 % of a core at 3 × 30 fps), a dart 174 ms (→ 423 ms after rest), a takeout 53 ms, calibrating 99 ms per camera, 99 MB peak
- [x] Faster evaluation (2026-12-24): 104 of the 110 ms of finding a dart went into `findRemovedShare()`, which worked out for every second pixel of every picture which bed of the board it shows. That map only changes with the camera model: now `findBedMap()`, worked out once per model (`BoardWatcher::setModel()`). Decoding/averaging the resting frames and comparing the pictures run per camera on their own threads. Mac: a dart 174 → 42 ms (→ 292 ms after rest), a takeout 53 → 23 ms; all positions of both recordings identical to the last digit, all tests pass
- [ ] Run `dartomat-benchmark` on the Pi 5 (and on a Pi 4 / Zero 2 W if at hand)
- [ ] Test on weaker models (Pi 4, possibly Pi 3 / Zero 2): which resolution/frame rate/number of cameras still works
- [ ] Tune parameters for the Pi (resolution, region of interest, frame rate)

## Phase 8 — Operation & Delivery

- [x] Pi: system service (systemd) that starts with the Pi and restarts after crashes (`setup/install_service.sh`)
- [x] Start without waiting for all cameras; missing ones are reported and added later
- [x] Pi: setup guide (install, camera mounting) in the README
- [x] Status every ten minutes in the log: frame rate and calibration of every camera, app connected, current problem
- [ ] Try it on the Pi: switch off and on, pull out a camera, kill the program

## Phase 9 — All-in-one Mode (Detection inside the App on Mac/Windows/Linux)

- [x] CMake option `DARTOMAT_WITH_LOCAL_DETECTION` (default off; never on iOS/Android): the app links `DartomatDetection` and OpenCV
- [x] `LocalDetection` transport in `Dartomat_app/device/`, a `DeviceTransport` like `SimulatedBoard`: runs the pipeline in its own threads, encodes its `DeviceMessage`s into protocol lines
- [x] Shown in the device list as "Cameras (local)"; auto-connect works as for boards
- [x] Settings: choose cameras
- [ ] Optional: show the control pictures of the calibration in the app (the camera images are local here)
- [ ] Test on macOS, Windows, Linux -- with recordings on macOS so far; live cameras untested everywhere
- [x] Mac package with the detection, with an OpenCV of our own (`setup/build_opencv.sh`, `package_macos.sh`)
- [x] One variant only (2026-12-23, at the user's request): every desktop app (Mac, Windows, Linux) has the detection built in (`DARTOMAT_WITH_LOCAL_DETECTION` is ON by default except on iOS/Android); a switch in the settings ("Detect darts with cameras on this computer", off by default) offers it. The package scripts have no `--with-detection` any more; Mac and Windows build the small OpenCV first if it isn't there; an existing build folder configured without the detection is started afresh
- [ ] Windows package with the detection -- prepared (`setup/build_opencv.ps1`, `package_windows.ps1`), never built yet

### Implementation notes (2026-12-22)

- **Build**: `-DDARTOMAT_WITH_LOCAL_DETECTION=ON` (plus OpenCV in `CMAKE_PREFIX_PATH`, on the Mac `/opt/homebrew/opt/opencv@4`). The top-level CMakeLists then adds `Dartomat_detection/` with only its libraries -- the Pi program, BLE tools and tests stay `DARTOMAT_BUILD_DETECTION`'s. `DartomatDevice` gets `device/LocalDetection` and the define `DARTOMAT_WITH_LOCAL_DETECTION`.
- **`LocalDetection`** (`Dartomat_app/device/`): a `DeviceTransport` next to Bluetooth and the simulator. Scans find "Cameras (local)" once at least two cameras are chosen or a recording is set. Connecting creates a `DartDetector` (cameras that aren't there yet are waited for, as on the Pi), sends the CAPABILITIES handshake (model `Dartomat-Cameras`, or `Dartomat-Recording` when replaying) and then passes every message of the detection on as a protocol line -- encoded in the detection's threads, delivered in the GUI thread. Disconnecting stops the detection. Its log (`detection.log`) and the pictures of unclear darts (`unclear/`) go into the app's data folder.
- **Cameras on Mac/Windows**: `LiveCamera` now also runs there: a camera's `path` is its number in the system's list, the pictures are compressed to JPEG again, the time stamp is the steady clock, exposure and white balance stay automatic (OpenCV has no common scale for them there; the Linux settings are V4L2's). `LocalDetection::findCameras()` tries the numbers 0..7 (on Linux it uses `discoverCameras()`). The app asks for the camera permission first (`QCameraPermission`, `NSCameraUsageDescription` in `app/Info.plist.in`).
- **Settings**: section "Cameras on this computer" (only in such a build): "Find cameras" lists them with switches (`SettingsController.localCameraIds`); a text field takes a recording folder to play instead (`localReplayFolder`, for testing). Changes take effect at the next connect.
- [x] Calibrate button and camera names (2026-12-30, the user: a button in the game to calibrate anew; "cam1 not available" although the notebook's front camera wasn't ticked). The game header has "⟲ Calibrate" while playing with these cameras (`DeviceController.recalibrateCameras()` → `DartDetector::recalibrate()`, all cameras; the detection starts afresh too, as after connecting -- the user noticed that disconnecting and connecting again brought takeouts back, so the button also gets it out of a stuck state; `testRecalibrateStartsAfresh` in the app); also for the Pi: the app sends `CALIBRATE` over Bluetooth, `AppLink` passes it to the detector (`testCalibrateCommand`). Messages named the chosen cameras "cam1, cam2, ..." in the order they were ticked, read as the computer's first camera; now as in the list ("/dev/video2", "USB 0:2:1.0" when not plugged in, "2" for "Camera 2"). Also chosen cameras that a search doesn't find (e.g. plugged into another USB port, which changes their id on Linux) were used without being shown; now listed after a search as "... (not connected)" in yellow, to untick
- [x] Cameras with other resolutions (2026-12-30, the user: "no fixed pixel values"). All pixel numbers in detection and calibration were measured at 1280x720; they now scale with the camera's picture (`getPixelScale()`: lengths with the factor, areas with its square; `toReferenceArea()`), so 1280x720 behaves exactly as before (recordings 23/23). The rough board finder votes at half the size of a 1280x720 picture whatever the camera's is; the model fitter weighs errors in such pixels. `testOtherResolutions` runs the scenes at 960x540, 1920x1080 and 2560x1440 (resized test pictures). Limits: below about 960x540 thin parts of the darts vanish in the noise filter (at 640x360 two darts pulled at once counted as one); at 960x540 a dart at the very edge next to a camera isn't recognized (reported, entered by hand). A different lens (wider angle at the same resolution) isn't scaled for. The config still asks the cameras for 1280x720, which most can do; larger pictures cost time on the Pi.
- **Tests**: `test_local_detection` (only in such a build) makes a 15 s recording from `tests/data/darts` (empty, d17, empty), replays it through `DeviceManager` and expects the handshake, `HIT 17 DOUBLE` once and the takeout. Also checked by hand with `recordings/2026-12-21_20-33-29` through the same path: all 9 darts and both takeouts as noted.
- **Packaging**: Homebrew's OpenCV pulls in 48 more libraries (~97 MB), among them ffmpeg with x264/x265 (GPL), and exists for Apple Silicon only. So the packages bring an OpenCV of their own: `setup/build_opencv.sh` (Mac) downloads OpenCV 4.14.0 and builds it static with just core, imgproc, imgcodecs (JPEG, PNG), videoio (AVFoundation, no ffmpeg, no plugins), calib3d, features2d and flann -- once per architecture, joined with lipo into `build-deps/opencv` (49 MB of static libraries; `libtegra_hal` is ARM-only, the linker skips it for Intel). `setup/build_opencv.ps1` does the same with Visual Studio (Media Foundation/DirectShow; `BUILD_WITH_STATIC_CRT=OFF`, so it links with Qt's /MD runtime) -- untested. Linux packages use the distribution's OpenCV (`package_linux.sh`).
  - `Dartomat_app/tools/package_macos.sh` builds `build-macos/Dartomat-<version>.dmg`: 60 MB (54 without the detection), universal, no library outside the bundle and the system. Checked: `test_local_detection` built the same way passes on arm64 and under Rosetta as x86_64; the packaged app starts.
- **Not done**: showing the calibration's control pictures in the app.

---

## Notes

- Keep the core (board geometry, sector mapping, game-event logic) free of OpenCV and Qt types where possible, so it stays testable with plain unit tests. That's the same principle as the app's Qt-free `core/`.
- The app already has a board simulator. Until the real detection works, the app can be tested against it; and the detection's BLE side can be checked against the app before the image processing is finished.
- Follow the app's conventions: `.h` headers, camelCase, `m`-prefixed members, `#ifndef` include guards, `getX()` getters.
