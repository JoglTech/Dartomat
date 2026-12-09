#!/usr/bin/env bash
# Installs everything needed to build and run Dartomat_detection on a
# Raspberry Pi (Raspberry Pi OS 64-bit, Debian 13 "trixie" or newer).
#
#   Dartomat_detection/setup/install_pi.sh
#
# Then build from the repository root:
#   cmake -S . -B build -G Ninja -DDARTOMAT_BUILD_APP=OFF -DDARTOMAT_BUILD_DETECTION=ON
#   cmake --build build
set -euo pipefail

if [[ "$(uname -s)" != "Linux" ]]; then
    echo "This script is for the Raspberry Pi (Linux)." >&2
    exit 1
fi

sudo apt-get update
sudo apt-get install -y \
    build-essential cmake ninja-build git pkg-config \
    qt6-base-dev qt6-connectivity-dev \
    libopencv-dev \
    v4l-utils \
    bluez

# Camera access without sudo.
if ! id -nG "$USER" | grep -qw video; then
    sudo usermod -aG video "$USER"
    echo "Added $USER to the 'video' group -- log out and back in once."
fi

# The BLE peripheral needs BlueZ >= 5.56 (D-Bus advertising API).
echo
echo "Versions:"
bluetoothctl --version
dpkg-query -W -f='  Qt Bluetooth ${Version}\n' libqt6bluetooth6 2>/dev/null || true
dpkg-query -W -f='  OpenCV ${Version}\n' libopencv-dev 2>/dev/null || true
cmake --version | head -1

sudo systemctl enable --now bluetooth
echo
echo "Done."
