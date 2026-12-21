#!/usr/bin/env bash
# Streams all USB webcams at the same time (MJPEG 1280x720) with manual
# exposure and white balance, reports each camera's frame rate, and saves
# one picture per camera (PROJECT_PLAN.md, Phase 0).
#
#   Dartomat_detection/setup/test_capture.sh [/dev/videoN ...]
#
# EXPOSURE=300 ./test_capture.sh   other exposure (higher is brighter, default 1000)
# Pictures go to ./camera_test/. The camera settings are reset afterwards.
set -euo pipefail

command -v v4l2-ctl >/dev/null || { echo "v4l2-ctl missing: sudo apt install v4l-utils" >&2; exit 1; }

exposure="${EXPOSURE:-1000}"
frames=300
out="camera_test"

devices=("$@")
if [[ ${#devices[@]} -eq 0 ]]; then
    for dev in /dev/video*; do
        v4l2-ctl -d "$dev" --info 2>/dev/null | grep -Eq "Bus info +: usb-" || continue
        v4l2-ctl -d "$dev" --list-formats-ext 2>/dev/null | grep -q "1280x720" || continue
        devices+=("$dev")
    done
fi
[[ ${#devices[@]} -gt 0 ]] || { echo "No USB camera with 1280x720 found." >&2; exit 1; }

mkdir -p "$out"

restore() {
    for dev in "${devices[@]}"; do
        v4l2-ctl -d "$dev" -c auto_exposure=3 -c white_balance_automatic=1 2>/dev/null || true
    done
}
trap restore EXIT

for dev in "${devices[@]}"; do
    # Switch the automatics off first; the manual values are locked until then.
    v4l2-ctl -d "$dev" --set-fmt-video=width=1280,height=720,pixelformat=MJPG >/dev/null
    v4l2-ctl -d "$dev" -c auto_exposure=1 -c white_balance_automatic=0
    v4l2-ctl -d "$dev" -c exposure_time_absolute="$exposure" -c white_balance_temperature=4600
    echo "$dev: $(v4l2-ctl -d "$dev" -C auto_exposure,exposure_time_absolute,white_balance_automatic | tr '\n' ' ')"
done

echo
echo "Streaming ${#devices[@]} camera(s) at once, about 10 seconds ..."
pids=()
for dev in "${devices[@]}"; do
    v4l2-ctl -d "$dev" --stream-mmap --stream-count="$frames" --stream-to=/dev/null \
        >"$out/$(basename "$dev").log" 2>&1 &
    pids+=("$!")
done

failed=0
for i in "${!devices[@]}"; do
    dev="${devices[$i]}"
    log="$out/$(basename "$dev").log"
    if wait "${pids[$i]}"; then
        fps="$(grep -oE '[0-9]+\.[0-9]+ fps' "$log" | tail -1 || true)"
        echo "  $dev: ${fps:-finished, no frame rate reported}"
    else
        failed=1
        echo "  $dev: FAILED"
        tail -3 "$log" | sed 's/^/      /'
    fi
done

echo
for dev in "${devices[@]}"; do
    picture="$out/$(basename "$dev").jpg"
    # In MJPEG mode one raw frame is a JPEG file. Skip the first frames
    # while the picture settles.
    if v4l2-ctl -d "$dev" --stream-mmap --stream-skip=30 --stream-count=1 --stream-to="$picture" >/dev/null 2>&1; then
        echo "Picture: $picture"
    else
        failed=1
        echo "Picture: $dev FAILED"
    fi
done
exit "$failed"
