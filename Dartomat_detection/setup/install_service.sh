#!/usr/bin/env bash
# Makes the Raspberry Pi start the detection by itself after switching on,
# and again if it should ever crash. Run it once, after building:
#
#   Dartomat_detection/setup/install_service.sh            install and start
#   Dartomat_detection/setup/install_service.sh --remove   back to starting by hand
set -euo pipefail

readonly name=dartomat-detector
readonly unit="/etc/systemd/system/$name.service"

if ! command -v systemctl > /dev/null; then
    echo "This script is for the Raspberry Pi (Linux with systemd)." >&2
    exit 1
fi
if [[ "$(id -u)" -eq 0 ]]; then
    echo "Run this as the user that owns the configuration, without sudo." >&2
    exit 1
fi

if [[ "${1:-}" == "--remove" ]]; then
    sudo systemctl disable --now "$name" || true
    sudo rm -f "$unit"
    sudo systemctl daemon-reload
    echo "Removed. The detection no longer starts by itself."
    exit 0
fi

setup="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$setup/../.." && pwd)"
program="$root/build/Dartomat_detection/detector/$name"
if [[ ! -x "$program" ]]; then
    echo "$program doesn't exist, build the project first." >&2
    exit 1
fi
if [[ ! -f "${XDG_CONFIG_HOME:-$HOME/.config}/dartomat/detector.json" ]]; then
    echo "No configuration yet. With all cameras plugged in, run first:" >&2
    echo "  $program --init-config" >&2
    exit 1
fi
if pgrep -f "/$name( |\$)" > /dev/null && ! systemctl is-active --quiet "$name"; then
    echo "$name is running in another terminal, stop it there first (Ctrl+C)." >&2
    exit 1
fi

content="$(< "$setup/$name.service.in")"
content="${content//@USER@/$(id -un)}"
content="${content//@ROOT@/$root}"
printf '%s\n' "$content" | sudo tee "$unit" > /dev/null
sudo systemctl daemon-reload
sudo systemctl enable "$name"
sudo systemctl restart "$name"
sleep 3
systemctl --no-pager --lines=15 status "$name"
echo
echo "Installed. The detection now starts together with the Pi."
