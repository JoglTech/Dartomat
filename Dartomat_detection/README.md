# Dartomat Detection

Detects steel-tip darts with 2–3 USB webcams and reports them to the
Dartomat app like a scoring board. Runs on a Raspberry Pi 5. What works
already and what comes next is in [PROJECT_PLAN.md](PROJECT_PLAN.md).

## Raspberry Pi

Raspberry Pi OS 64-bit (trixie). From the repository root:

```bash
./Dartomat_detection/setup/install_pi.sh      # once
cmake -S . -B build -G Ninja -DDARTOMAT_BUILD_APP=OFF -DDARTOMAT_BUILD_DETECTION=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

First start, with all cameras plugged in:

```bash
./build/Dartomat_detection/detector/dartomat-detector --init-config
./build/Dartomat_detection/detector/dartomat-detector --check
```

`--check` runs all cameras for five seconds and fails if one doesn't
deliver the configured size and frame rate or can't be calibrated. The reported brightness helps
with setting `capture.exposure`.

Only one program can use a camera at a time, so stop other dart software
(e.g. Autodarts) first.

### Start with the Pi

```bash
./Dartomat_detection/setup/install_service.sh
```

From then on the detection starts when the Pi is switched on, without
anybody logging in, and again within seconds if it should ever crash. A
camera that isn't there yet is added as soon as it is plugged in; the app
shows which one is missing. Only the first installation needs this script.

| | |
|---|---|
| Is it running? | `systemctl status dartomat-detector` |
| Watch the log | `tail -f ~/.local/share/dartomat/detector.log` |
| Stop, e.g. to record or for `--check` | `sudo systemctl stop dartomat-detector` |
| Start again | `sudo systemctl start dartomat-detector` |
| After an update | `git pull && cmake --build build && sudo systemctl restart dartomat-detector` |
| No longer start with the Pi | `./Dartomat_detection/setup/install_service.sh --remove` |

Every ten minutes the log gets a line with the frame rate and calibration of
each camera, whether an app is connected, and the current problem, if any.

### Mounting the cameras

- Three cameras all around the board, about 120° apart; two work, but less
  accurately.
- About 40 cm from the bull, in front of the board and out of the darts'
  way, looking at the bull at an angle. Each has to see the whole
  board including the number ring.
- Fixed firmly. A camera that moves is calibrated again, but darts may be
  missed until then.
- Even light from all around, e.g. an LED ring, which has to be on whenever
  darts are thrown.
- One USB port per camera, always the same one. After changing ports, delete
  `~/.config/dartomat/detector.json` and run `--init-config` again.

## Calibration

Happens by itself at every start and whenever a camera was unplugged. There
is nothing to align or mark: each camera is located from a picture of the
board, using its rings and wires, and the 20 is found by reading the number
ring. Darts may stay in the board, but nobody should stand in front of it;
until the board is visible all around, the detector keeps trying and tells
the app after a few seconds (`ERROR 3`).

A camera that is moved while the detector runs is noticed at the next
takeout, or when its view changes a lot, and calibrated again within a few
seconds.

`--check` saves a control picture per camera, `calibration-<camera>.jpg`, in
`~/.local/share/dartomat/` (or the folder given with `--pictures`). The
drawn lines must lie on the wires and the yellow numbers next to the real
ones.

## Detecting darts

Starts as soon as the cameras are calibrated. **The board should be empty
then**: the board as it is at that moment counts as empty, so darts that are
already in it aren't reported. When something has moved and is at rest again
for a quarter of a second, the new picture is compared with the last one.
Every camera shows the axis of the new dart, and together they give the
point where it entered the board. A hand, a dart bouncing off, somebody
walking by or a change of the light doesn't count.

The log says "Ready for darts" when it starts, and shows the position of every dart, its distance to the nearest wire
and how long it took.

When something changes that isn't recognized as a dart, the cameras disagree
about one, or it is less than a millimetre from a wire, the pictures from before and after are kept in
`~/.local/share/dartomat/unclear/<date>_<time>/`, together with the reason.
Only the last 60 cases are kept.

## Connecting the app

```bash
./build/Dartomat_detection/detector/dartomat-detector
```

Then search for boards in the app on another device and connect to
"Dartomat Board" (see `boardName` below). Start the detector first; if the
connection breaks, the app reconnects by itself. Darts that are thrown while
no app is connected are only logged. `--no-bluetooth` leaves out Bluetooth.

Besides hits and takeouts the app shows these messages. 1, 2, 3, 6 and 8 keep
the detection from working properly and stay at the top of the app until that is solved,
the others appear briefly in a game:

| Code | Meaning |
|---|---|
| 1, 2 | A camera isn't there since the start, or stopped working; the others carry on |
| 3 | A camera can't make out the board |
| 4 | A dart wasn't recognized, please enter it in the app |
| 5 | A dart fell out after it was counted, please correct the score |
| 6 | Too dark to see the board; it starts by itself once there is light |
| 7 | The dart just counted is so close to a wire that the cameras disagree |
| 8 | The picture doesn't come to rest for 15 seconds: something keeps moving, or the light flickers a lot |

To try only the connection, without cameras, use
`./build/Dartomat_detection/tools/ble_check/dartomat-ble-check` and type
darts like `t20`. macOS doesn't let programs started in a terminal use
Bluetooth, so the link works on the Pi only.

## Recordings

```bash
./build/Dartomat_detection/tools/record/dartomat-record
```

records all cameras to `recordings/<date>_<time>/`. After every dart type
what it really hit (`t20`, `d16`, `s5`, `bull`, `bullseye`, `miss`), after
pulling the darts `takeout`. `undo` takes back the last entry, `quit` ends
the recording. It also stops by itself when less than 500 MB are free.

A recording can replace the cameras on any computer:

```bash
dartomat-detector --replay <folder>           # in real time
dartomat-detector --replay <folder> --check   # as fast as possible, with a report
```

How well the detection does on recordings, compared with what was typed in:

```bash
./build/Dartomat_detection/tools/evaluate/dartomat-evaluate recordings/*
```

It lists every dart with its position and exits with 1 if anything differs.
`--without 2` leaves out the second camera.

The file format is described in [recording/Recording.h](recording/Recording.h).

## Mac (development)

Everything builds on the Mac, but live cameras work on Linux only, so use
recordings here. OpenCV 4 like on the Pi, not 5:

```bash
brew install cmake ninja qt opencv@4
cmake -S . -B build -G Ninja -DDARTOMAT_BUILD_DETECTION=ON \
      "-DCMAKE_PREFIX_PATH=/opt/homebrew;/opt/homebrew/opt/opencv@4"
```

## Configuration

`~/.config/dartomat/detector.json`, or any file given with `--config`.
Missing settings use the defaults shown; unknown ones cause a warning.

| Setting | Default | Meaning |
|---|---|---|
| `boardName` | `Dartomat Board` | Name in the app's device list |
| `cameras[].name` | – | Any name, each only once |
| `cameras[].path` | – | `/dev/v4l/by-path/…`, i.e. the USB port. Replugging a camera elsewhere means changing this |
| `cameras[].enabled` | `true` | At least two cameras must be enabled |
| `capture.width`, `.height` | `1280`, `720` | Picture size |
| `capture.framesPerSecond` | `30` | |
| `capture.exposure` | `1000` | Fixed exposure on the camera's own scale, higher is brighter. White fields should be bright but not washed out |
| `capture.whiteBalance` | `4600` | Fixed white balance in Kelvin |
| `logging.level` | `info` | `debug`, `info`, `warning` or `error` |
| `logging.file` | empty | Empty: `~/.local/share/dartomat/detector.log`. At 5 MB it moves to `detector.log.1` |

Exit codes: 0 fine, 1 camera problem, 2 configuration problem.
