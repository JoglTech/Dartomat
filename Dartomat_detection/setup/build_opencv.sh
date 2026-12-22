#!/usr/bin/env bash
# Builds the small OpenCV the app brings along when it runs the detection
# itself (DARTOMAT_WITH_LOCAL_DETECTION) -- for the macOS package.
#
#   Dartomat_detection/setup/build_opencv.sh
#
# Result: build-deps/opencv (in the repository) with static libraries for
# Apple Silicon and Intel in one, used by Dartomat_app/tools/package_macos.sh
# --with-detection. Takes a few minutes; run it again only for another
# version.
#
# Only what the detection uses: core, imgproc, imgcodecs (JPEG, PNG),
# videoio (the system's camera interface), calib3d, features2d, flann. No
# ffmpeg and no other video libraries: they would bring licenses (GPL) and
# about 100 MB along. OpenCV itself is Apache 2.0.
#
# The Pi and Linux packages use the distribution's OpenCV instead; Windows
# has setup/build_opencv.ps1.
set -euo pipefail

version="${OPENCV_VERSION:-4.14.0}"
root="$(cd "$(dirname "$0")/../.." && pwd)"
deps="$root/build-deps"
prefix="$deps/opencv"
source="$deps/opencv-$version"
jobs="$(( $(sysctl -n hw.ncpu) / 2 ))"

mkdir -p "$deps"
if [[ ! -d "$source" ]]; then
    curl -fL "https://github.com/opencv/opencv/archive/refs/tags/$version.tar.gz" -o "$deps/opencv-$version.tar.gz"
    tar -xzf "$deps/opencv-$version.tar.gz" -C "$deps"
    rm "$deps/opencv-$version.tar.gz"
fi

options=(
    -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 # like Qt 6.11
    -DBUILD_SHARED_LIBS=OFF
    -DBUILD_LIST=core,imgproc,imgcodecs,videoio,calib3d,features2d,flann
    -DBUILD_TESTS=OFF -DBUILD_PERF_TESTS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_DOCS=OFF -DBUILD_opencv_apps=OFF
    -DBUILD_JAVA=OFF -DBUILD_opencv_python3=OFF -DBUILD_opencv_python_bindings_generator=OFF
    # Pictures: JPEG (the cameras' format) and PNG, from OpenCV's own copies.
    -DWITH_JPEG=ON -DBUILD_JPEG=ON -DWITH_PNG=ON -DBUILD_PNG=ON -DBUILD_ZLIB=ON
    -DWITH_TIFF=OFF -DWITH_WEBP=OFF -DWITH_OPENJPEG=OFF -DWITH_JASPER=OFF -DWITH_OPENEXR=OFF
    -DWITH_AVIF=OFF -DWITH_IMGCODEC_HDR=OFF -DWITH_IMGCODEC_SUNRASTER=OFF -DWITH_IMGCODEC_PXM=OFF
    -DWITH_IMGCODEC_PFM=OFF -DWITH_GDAL=OFF -DWITH_GDCM=OFF -DWITH_SPNG=OFF
    # Cameras through AVFoundation only.
    -DWITH_AVFOUNDATION=ON -DWITH_FFMPEG=OFF -DWITH_GSTREAMER=OFF -DWITH_1394=OFF -DWITH_GPHOTO2=OFF
    -DVIDEOIO_ENABLE_PLUGINS=OFF
    # Nothing that would need downloads or more libraries at run time.
    -DWITH_OPENCL=OFF -DWITH_IPP=OFF -DWITH_TBB=OFF -DWITH_OPENMP=OFF -DWITH_ITT=OFF -DWITH_LAPACK=OFF
    -DWITH_EIGEN=OFF -DWITH_PROTOBUF=OFF -DWITH_ADE=OFF -DWITH_KLEIDICV=OFF -DWITH_FLATBUFFERS=OFF
    -DWITH_QT=OFF -DWITH_GTK=OFF -DWITH_VTK=OFF -DWITH_OBSENSOR=OFF
    -DOPENCV_GENERATE_PKGCONFIG=OFF
)

# One build per architecture; their libraries are joined below.
build_arch() {
    local arch="$1"
    local extra=()
    if [[ "$arch" == x86_64 ]]; then
        # libjpeg-turbo's x86 SIMD code needs the NASM assembler.
        command -v nasm >/dev/null || extra+=(-DENABLE_LIBJPEG_TURBO_SIMD=OFF)
    fi
    cmake -S "$source" -B "$deps/opencv-build-$arch" "${options[@]}" "${extra[@]+"${extra[@]}"}" \
        -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_INSTALL_PREFIX="$deps/opencv-$arch" >/dev/null
    cmake --build "$deps/opencv-build-$arch" --parallel "$jobs"
    cmake --install "$deps/opencv-build-$arch" >/dev/null
}

build_arch arm64 > "$deps/opencv-arm64.log" 2>&1 &
arm=$!
build_arch x86_64 > "$deps/opencv-x86_64.log" 2>&1 &
intel=$!
wait "$arm" || { echo "arm64 build failed, see $deps/opencv-arm64.log" >&2; exit 1; }
wait "$intel" || { echo "x86_64 build failed, see $deps/opencv-x86_64.log" >&2; exit 1; }

rm -rf "$prefix"
cp -R "$deps/opencv-arm64" "$prefix"
while IFS= read -r library; do
    relative="${library#"$deps/opencv-arm64/"}"
    # Some exist for one architecture only (libtegra_hal: ARM code); the
    # linker skips them for the other one.
    if [[ -f "$deps/opencv-x86_64/$relative" ]]; then
        lipo -create "$library" "$deps/opencv-x86_64/$relative" -output "$prefix/$relative"
    fi
done < <(find "$deps/opencv-arm64" -name "*.a")

echo "OpenCV $version for arm64 and x86_64: $prefix"
