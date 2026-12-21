#!/usr/bin/env bash
# Shows what each connected USB webcam supports -- the facts needed to
# choose cameras (PROJECT_PLAN.md, Phase 0): formats/resolutions/frame
# rates, and whether exposure, white balance and focus can be set manually.
#
#   Dartomat_detection/setup/check_cameras.sh
#
# Needs v4l-utils (installed by install_pi.sh). Linux only.
set -euo pipefail

command -v v4l2-ctl >/dev/null || { echo "v4l2-ctl missing: sudo apt install v4l-utils" >&2; exit 1; }

v4l2-ctl --list-devices
echo

for dev in /dev/video*; do
    # Only USB cameras; the Pi's own image/video hardware shows up here too.
    v4l2-ctl -d "$dev" --info 2>/dev/null | grep -Eq "Bus info +: usb-" || continue
    # Webcams expose extra metadata nodes without capture formats; skip them.
    formats="$(v4l2-ctl -d "$dev" --list-formats-ext 2>/dev/null || true)"
    grep -q "Size:" <<<"$formats" || continue

    echo "==================== $dev ===================="
    v4l2-ctl -d "$dev" --info 2>/dev/null | grep -E "Card type|Bus info" | sort -u || true
    if [[ -e /dev/v4l/by-id ]]; then
        echo "Stable path(s):"
        find /dev/v4l/by-id /dev/v4l/by-path -lname "*$(basename "$dev")" 2>/dev/null | sed 's/^/  /'
    fi
    echo
    echo "--- Formats (want MJPG at 1280x720 or higher, >= 30 fps)"
    echo "$formats" | grep -E "\[[0-9]+\]|Size|Interval" | sed 's/^\s*/  /'
    echo
    echo "--- Manual controls (want: auto exposure off, manual exposure, manual white balance, focus off/manual)"
    v4l2-ctl -d "$dev" --list-ctrls 2>/dev/null \
        | grep -Ei "exposure|white_balance|focus|gain|power_line" | sed 's/^\s*/  /' || echo "  (none found)"
    echo
done
