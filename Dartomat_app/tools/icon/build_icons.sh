#!/usr/bin/env bash
# Regenerates every icon file in app/resources/icons/ from the SVG source.
#
#   tools/icon/build_icons.sh
#
# Needs: python3, a Qt 6 installation with the Svg module (found via
# CMAKE_PREFIX_PATH or the default search), and macOS's iconutil for the
# .icns and sips for the iOS icon (both skipped elsewhere).
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
out="$root/app/resources/icons"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 "$here/make_icon_svg.py"

cmake -S "$here" -B "$work/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$work/build" >/dev/null

mkdir -p "$out" "$work/png"
QT_QPA_PLATFORM=offscreen "$work/build/render_icons" "$here/dartomat.svg" "$work/png" \
    16 32 64 128 256 512 1024

cp "$work/png/icon_1024.png" "$out/dartomat-1024.png"
cp "$work/png/icon_256.png" "$out/dartomat-256.png"
cp "$work/png/dartomat.ico" "$out/dartomat.ico"

# iOS: one 1024 px picture in the asset catalog, without alpha channel
# (the App Store refuses icons with one); sips is macOS-only.
if command -v sips >/dev/null; then
    mkdir -p "$work/ios"
    QT_QPA_PLATFORM=offscreen "$work/build/render_icons" "$here/dartomat-ios.svg" "$work/ios" 1024
    sips -s format jpeg -s formatOptions 100 "$work/ios/icon_1024.png" --out "$work/ios/icon.jpg" >/dev/null
    sips -s format png "$work/ios/icon.jpg" --out "$root/app/ios/Assets.xcassets/AppIcon.appiconset/AppIcon.png" >/dev/null
fi

# Android: the foreground layer of the adaptive icon, 108 dp per density.
mkdir -p "$work/android"
QT_QPA_PLATFORM=offscreen "$work/build/render_icons" "$here/dartomat-android.svg" "$work/android" \
    108 162 216 324 432
for pair in mdpi:108 hdpi:162 xhdpi:216 xxhdpi:324 xxxhdpi:432; do
    dir="$root/app/android/res/mipmap-${pair%%:*}"
    mkdir -p "$dir"
    cp "$work/android/icon_${pair##*:}.png" "$dir/ic_launcher_foreground.png"
done

if command -v iconutil >/dev/null; then
    set_dir="$work/dartomat.iconset"
    mkdir -p "$set_dir"
    for size in 16 32 128 256 512; do
        cp "$work/png/icon_${size}.png" "$set_dir/icon_${size}x${size}.png"
        cp "$work/png/icon_$((size * 2)).png" "$set_dir/icon_${size}x${size}@2x.png"
    done
    iconutil -c icns "$set_dir" -o "$out/dartomat.icns"
fi

echo "icons written to $out"
ls -la "$out"
