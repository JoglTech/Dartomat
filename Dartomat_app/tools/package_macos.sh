#!/usr/bin/env bash
# Builds the self-contained macOS app and a .dmg to install it from.
#
#   Dartomat_app/tools/package_macos.sh
#
# Result: build-macos/Dartomat-<version>.dmg with Dartomat.app (for Apple
# Silicon and Intel Macs, Qt inside) and a link to /Applications to drag it
# onto.
#
# The app can also detect the darts itself with cameras connected to the Mac
# (all-in-one mode, switched on in its settings). For that the small OpenCV
# of Dartomat_detection/setup/build_opencv.sh is linked in; it is built
# first if build-deps/opencv doesn't have it yet (takes a few minutes; or
# set OPENCV_DIR to another one's lib/cmake/opencv4).
#
# Signing: without anything set, the app is signed ad hoc. That runs on this
# Mac; other Macs refuse a downloaded copy until it is opened once with
# right-click > Open (or System Settings > Privacy & Security > Open Anyway).
# For a version that opens everywhere without asking, set
#   DARTOMAT_MAC_SIGN_IDENTITY   "Developer ID Application: <name> (<team>)"
#   DARTOMAT_NOTARY_PROFILE      a profile stored with
#                                `xcrun notarytool store-credentials`
# (both need a paid Apple developer account).
#
# Needs the official Qt for macOS with the Bluetooth module (default
# ~/Qt/6.11.1/macos, else set QT_MACOS) -- not Homebrew's, whose libraries
# are for Apple Silicon only and pull in more Homebrew libraries. With the
# Multimedia and TextToSpeech modules too, the app has sound and the caller:
#   aqt install-qt mac desktop 6.11.1 clang_64 -m qtconnectivity qtmultimedia qtspeech -O ~/Qt
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
qt="${QT_MACOS:-$HOME/Qt/6.11.1/macos}"
identity="${DARTOMAT_MAC_SIGN_IDENTITY:--}"
version="$(sed -nE 's/^[[:space:]]*VERSION ([0-9.]+)$/\1/p' "$root/Dartomat_app/CMakeLists.txt" | head -1)"

build="$root/build-macos"
name="Dartomat-$version"

opencv="${OPENCV_DIR:-$root/build-deps/opencv/lib/cmake/opencv4}"
if [[ ! -f "$opencv/OpenCVConfig.cmake" ]]; then
    if [[ -n "${OPENCV_DIR:-}" ]]; then
        echo "No OpenCV in $opencv" >&2
        exit 1
    fi
    "$root/Dartomat_detection/setup/build_opencv.sh"
fi
# A build folder made with an older layout of the libraries is started
# afresh: moc keeps code of files that moved to another library, and the link
# then fails ("undefined reference to ... LocalDetection"). Raise the number
# whenever files move between libraries.
layout=2
if [[ -d "$build" && "$(cat "$build/.dartomat-layout" 2>/dev/null)" != "$layout" ]]; then
    rm -rf "$build"
fi
mkdir -p "$build"
echo "$layout" > "$build/.dartomat-layout"

"$qt/bin/qt-cmake" -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DDARTOMAT_BUILD_TESTS=OFF \
    -DDARTOMAT_WITH_LOCAL_DETECTION=ON -DOpenCV_DIR="$opencv"
cmake --build "$build"

app="$build/Dartomat_app/app/Dartomat.app"
# Start from a fresh copy: macdeployqt doesn't clean up after itself.
stage="$build/dmg"
rm -rf "$stage"
mkdir -p "$stage"
cp -R "$app" "$stage/"

deploy_args=(-qmldir="$root/Dartomat_app/app/qml")
if [[ "$identity" != "-" ]]; then
    deploy_args+=(-sign-for-notarization="$identity")
fi
# It copies every SQL driver of Qt; the ones besides SQLite need database
# client libraries that aren't there, so it complains about those -- they
# are taken out again right after.
"$qt/bin/macdeployqt" "$stage/Dartomat.app" "${deploy_args[@]}" 2>&1 \
    | grep -vE "libmimerapi|libiodbc|libpq|qsqlodbc|qsqlpsql|qsqlmimer" || true
find "$stage/Dartomat.app/Contents/PlugIns/sqldrivers" -type f ! -name "libqsqlite.dylib" -delete

if [[ "$identity" == "-" ]]; then
    # Apple Silicon only runs signed code; macdeployqt changed the binaries.
    codesign --force --deep --sign - "$stage/Dartomat.app"
fi
codesign --verify --deep --strict "$stage/Dartomat.app"

ln -s /Applications "$stage/Applications"
dmg="$build/$name.dmg"
rm -f "$dmg"
if diskutil image create from --help 2>&1 | grep -q -- "--volumeName"; then
    # macOS 26 and later; hdiutil's create is deprecated there. (macOS 15
    # has "diskutil image create from" too, but without --volumeName.)
    diskutil image create from --format UDZO --volumeName "Dartomat $version" "$stage" "$dmg" >/dev/null
else
    hdiutil create -volname "Dartomat $version" -srcfolder "$stage" -format UDZO "$dmg" >/dev/null
fi

if [[ "$identity" != "-" ]]; then
    codesign --sign "$identity" "$dmg"
    if [[ -n "${DARTOMAT_NOTARY_PROFILE:-}" ]]; then
        xcrun notarytool submit "$dmg" --keychain-profile "$DARTOMAT_NOTARY_PROFILE" --wait
        xcrun stapler staple "$dmg"
    fi
fi

echo "DMG: $dmg"
