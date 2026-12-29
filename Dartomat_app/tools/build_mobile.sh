#!/usr/bin/env bash
# Builds the app for iPhone/iPad or Android (on a Mac).
#
#   Dartomat_app/tools/build_mobile.sh ios [<team id>]
#       Generates build-ios/Dartomat.xcodeproj and builds it for devices.
#       To put it on an iPhone/iPad: open the project in Xcode, pick the
#       device and press Run. Signing needs your Apple developer team id
#       (Xcode > Settings > Accounts; a free Apple ID works too, its apps
#       then run for 7 days). It is remembered after the first time.
#
#   Dartomat_app/tools/build_mobile.sh android [install]
#       Builds build-android/Dartomat.apk; "install" also puts it on the
#       phone connected by USB (with USB debugging on) or a running emulator.
#       The APK is signed with the Android debug key unless these are set:
#       QT_ANDROID_KEYSTORE_PATH, QT_ANDROID_KEYSTORE_ALIAS,
#       QT_ANDROID_KEYSTORE_STORE_PASS, QT_ANDROID_KEYSTORE_KEY_PASS.
#
# Needs Qt for iOS/Android with the matching desktop Qt next to it (default
# ~/Qt/6.11.1, else set QT_ROOT), Xcode for iOS, and for Android the SDK
# (default ~/Library/Android/sdk, else ANDROID_SDK_ROOT) with NDK
# 27.2.12479018 and JDK 17 (JAVA_HOME, default Homebrew's openjdk@17).
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
qt_root="${QT_ROOT:-$HOME/Qt/6.11.1}"
# The desktop Qt of the machine building it, for moc, qmlcachegen and co.
# (Android can also be built on Linux, e.g. by the GitHub workflow.)
if [[ "$(uname)" == Linux ]]; then
    qt_host="$qt_root/gcc_64"
else
    qt_host="$qt_root/macos"
fi
platform="${1:-}"

case "$platform" in
ios)
    team_args=()
    if [[ -n "${2:-}" ]]; then
        team_args=("-DDARTOMAT_IOS_TEAM=$2")
    fi
    "$qt_root/ios/bin/qt-cmake" -S "$root" -B "$root/build-ios" -G Xcode \
        -DDARTOMAT_BUILD_TESTS=OFF -DQT_HOST_PATH="$qt_root/macos" "${team_args[@]+"${team_args[@]}"}"
    if grep -q "^DARTOMAT_IOS_TEAM:STRING=.\+" "$root/build-ios/CMakeCache.txt"; then
        cmake --build "$root/build-ios" --config Release -- -sdk iphoneos -allowProvisioningUpdates
    else
        # Without a team only a compile check is possible.
        cmake --build "$root/build-ios" --config Release -- -sdk iphoneos CODE_SIGNING_ALLOWED=NO
        echo "Built without signing. To run it on a device, pass your team id: $0 ios <team id>"
    fi
    echo "Xcode project: $root/build-ios/Dartomat.xcodeproj"
    ;;

android)
    sdk="${ANDROID_SDK_ROOT:-$HOME/Library/Android/sdk}"
    export JAVA_HOME="${JAVA_HOME:-$(brew --prefix openjdk@17)/libexec/openjdk.jdk/Contents/Home}"

    if [[ -z "${QT_ANDROID_KEYSTORE_PATH:-}" ]]; then
        # The debug key every Android tool uses; enough to install the app.
        keystore="$HOME/.android/debug.keystore"
        if [[ ! -f "$keystore" ]]; then
            mkdir -p "$(dirname "$keystore")"
            "$JAVA_HOME/bin/keytool" -genkeypair -keystore "$keystore" -storepass android -keypass android \
                -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 \
                -dname "CN=Android Debug,O=Android,C=US" >/dev/null
        fi
        export QT_ANDROID_KEYSTORE_PATH="$keystore" QT_ANDROID_KEYSTORE_ALIAS=androiddebugkey
        export QT_ANDROID_KEYSTORE_STORE_PASS=android QT_ANDROID_KEYSTORE_KEY_PASS=android
    fi

    "$qt_root/android_arm64_v8a/bin/qt-cmake" -S "$root" -B "$root/build-android" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DDARTOMAT_BUILD_TESTS=OFF -DQT_ANDROID_SIGN_APK=ON \
        -DANDROID_SDK_ROOT="$sdk" -DANDROID_NDK_ROOT="$sdk/ndk/27.2.12479018" -DQT_HOST_PATH="$qt_host"
    cmake --build "$root/build-android" --target apk

    apk="$(find "$root/build-android/Dartomat_app/app/android-build/build/outputs/apk/release" \
        -name "*-signed.apk" | head -1)"
    cp "$apk" "$root/build-android/Dartomat.apk"
    echo "APK: $root/build-android/Dartomat.apk"

    if [[ "${2:-}" == "install" ]]; then
        "$sdk/platform-tools/adb" install -r "$root/build-android/Dartomat.apk"
    fi
    ;;

*)
    echo "usage: $0 ios [<team id>] | android [install]" >&2
    exit 1
    ;;
esac
