#!/usr/bin/env bash
# Builds the app's .deb package on Linux.
#
#   Dartomat_app/tools/package_linux.sh [install]
#
# Result: build-linux/packages/dartomat_<version>_<arch>.deb; "install" also
# installs it (asks for the sudo password). Afterwards Dartomat is in the
# desktop's app menu, and "dartomat" starts it.
#
# The app can also detect the darts itself with cameras connected to the
# computer (all-in-one mode, switched on in its settings), using the
# distribution's OpenCV.
#
# For Debian 13+, Raspberry Pi OS (Bookworm or later) and Ubuntu 24.10+ --
# the app needs Qt 6.5 or newer from the distribution, and the package uses
# that Qt instead of bringing its own. Build on the kind of machine it is
# for: a .deb from the Pi runs on other 64-bit ARM Debian systems, one from
# a PC on other x86-64 ones.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
build="$root/build-linux"

needed=(cmake g++ dpkg-dev qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools
        qt6-connectivity-dev libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls
        qml6-module-qtquick-layouts qml6-module-qtquick-templates qml6-module-qtqml-workerscript
        libopencv-dev)
missing=()
for package in "${needed[@]}"; do
    if ! dpkg-query -W -f='${Status}' "$package" 2>/dev/null | grep -q "install ok installed"; then
        missing+=("$package")
    fi
done
if (( ${#missing[@]} > 0 )); then
    echo "Missing packages; install them with:" >&2
    echo "  sudo apt install ${missing[*]}" >&2
    exit 1
fi

# A build folder from before the detection was always part of the app:
# switching it over leaves parts unbuilt (moc misses the added files), so
# start afresh.
if grep -q "DARTOMAT_WITH_LOCAL_DETECTION:BOOL=OFF" "$build/CMakeCache.txt" 2>/dev/null; then
    rm -rf "$build"
fi

cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release \
    -DDARTOMAT_BUILD_APP=ON -DDARTOMAT_BUILD_DETECTION=OFF -DDARTOMAT_BUILD_TESTS=OFF \
    -DDARTOMAT_WITH_LOCAL_DETECTION=ON
cmake --build "$build" --parallel
(cd "$build" && cpack)

deb="$(ls -t "$build"/packages/*.deb | head -1)"
echo "Package: $deb"

if [[ "${1:-}" == "install" ]]; then
    sudo apt install -y "$deb"
fi
