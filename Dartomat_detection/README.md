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
deliver the configured size and frame rate. The reported brightness helps
with setting `capture.exposure`.

Only one program can use a camera at a time, so stop other dart software
(e.g. Autodarts) first.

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
| `boardName` | `Dartomat Board` | Name in the app's device list (used from Phase 6 on) |
| `cameras[].name` | – | Any name, each only once |
| `cameras[].path` | – | `/dev/v4l/by-path/…`, i.e. the USB port. Replugging a camera elsewhere means changing this |
| `cameras[].enabled` | `true` | At least two cameras must be enabled |
| `capture.width`, `.height` | `1280`, `720` | Picture size |
| `capture.framesPerSecond` | `30` | |
| `capture.exposure` | `166` | Fixed exposure in 0.1 ms |
| `capture.whiteBalance` | `4600` | Fixed white balance in Kelvin |
| `logging.level` | `info` | `debug`, `info`, `warning` or `error` |
| `logging.file` | empty | Empty: `~/.local/share/dartomat/detector.log`. At 5 MB it moves to `detector.log.1` |

Exit codes: 0 fine, 1 camera problem, 2 configuration problem.
