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

Only one program can use a camera at a time, so stop other dart software
(e.g. Autodarts) first.

## Mac (development)

Library, tests and program also build on the Mac (`brew install cmake ninja qt`);
add `-DCMAKE_PREFIX_PATH=/opt/homebrew` to the `cmake -S` line. Cameras are
found by USB port on Linux only, so `--init-config` finds none here.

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

The `capture` settings take effect in Phase 2.

Exit codes: 0 fine, 1 camera problem, 2 configuration problem.
