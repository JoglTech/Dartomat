# Builds the small OpenCV the app brings along when it runs the detection
# itself (DARTOMAT_WITH_LOCAL_DETECTION) -- for the Windows package.
#
#   powershell -ExecutionPolicy Bypass -File Dartomat_detection\setup\build_opencv.ps1 [-Version 4.14.0]
#
# Result: build-deps\opencv (in the repository) with static libraries, used
# by Dartomat_app\tools\package_windows.ps1 (which runs this if needed). Needs Visual
# Studio with "Desktop development with C++". Takes a few minutes.
#
# Only what the detection uses: core, imgproc, imgcodecs (JPEG, PNG),
# videoio (Media Foundation / DirectShow cameras), calib3d, features2d,
# flann. No ffmpeg: it would bring GPL parts and about 100 MB along.
# OpenCV itself is Apache 2.0. The macOS counterpart is build_opencv.sh.
param(
    [string]$Version = "4.14.0"
)
$ErrorActionPreference = "Stop"

$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$deps = Join-Path $root "build-deps"
$source = Join-Path $deps "opencv-$Version"
$build = Join-Path $deps "opencv-build"
$prefix = Join-Path $deps "opencv"

New-Item -ItemType Directory -Force -Path $deps | Out-Null
if (-not (Test-Path $source)) {
    $zip = Join-Path $deps "opencv-$Version.zip"
    Invoke-WebRequest "https://github.com/opencv/opencv/archive/refs/tags/$Version.zip" -OutFile $zip
    Expand-Archive $zip -DestinationPath $deps
    Remove-Item $zip
}

function Invoke-Step([scriptblock]$Step) {
    & $Step
    if ($LASTEXITCODE -ne 0) { throw "Failed: $Step" }
}

$options = @(
    "-DBUILD_SHARED_LIBS=OFF",
    # The same C++ runtime as Qt and the app (/MD), or they can't be linked.
    "-DBUILD_WITH_STATIC_CRT=OFF",
    "-DBUILD_LIST=core,imgproc,imgcodecs,videoio,calib3d,features2d,flann",
    "-DBUILD_TESTS=OFF", "-DBUILD_PERF_TESTS=OFF", "-DBUILD_EXAMPLES=OFF", "-DBUILD_DOCS=OFF", "-DBUILD_opencv_apps=OFF",
    "-DBUILD_JAVA=OFF", "-DBUILD_opencv_python3=OFF", "-DBUILD_opencv_python_bindings_generator=OFF",
    "-DWITH_JPEG=ON", "-DBUILD_JPEG=ON", "-DWITH_PNG=ON", "-DBUILD_PNG=ON", "-DBUILD_ZLIB=ON",
    "-DWITH_TIFF=OFF", "-DWITH_WEBP=OFF", "-DWITH_OPENJPEG=OFF", "-DWITH_JASPER=OFF", "-DWITH_OPENEXR=OFF",
    "-DWITH_AVIF=OFF", "-DWITH_IMGCODEC_HDR=OFF", "-DWITH_IMGCODEC_SUNRASTER=OFF", "-DWITH_IMGCODEC_PXM=OFF",
    "-DWITH_IMGCODEC_PFM=OFF", "-DWITH_GDAL=OFF", "-DWITH_GDCM=OFF", "-DWITH_SPNG=OFF",
    "-DWITH_MSMF=ON", "-DWITH_DSHOW=ON", "-DWITH_FFMPEG=OFF", "-DWITH_GSTREAMER=OFF", "-DWITH_OBSENSOR=OFF",
    "-DVIDEOIO_ENABLE_PLUGINS=OFF",
    "-DWITH_OPENCL=OFF", "-DWITH_DIRECTX=OFF", "-DWITH_IPP=OFF", "-DWITH_TBB=OFF", "-DWITH_OPENMP=OFF",
    "-DWITH_ITT=OFF", "-DWITH_LAPACK=OFF", "-DWITH_EIGEN=OFF", "-DWITH_PROTOBUF=OFF", "-DWITH_ADE=OFF",
    "-DWITH_FLATBUFFERS=OFF", "-DWITH_QT=OFF", "-DWITH_VTK=OFF", "-DWITH_WIN32UI=OFF",
    "-DOPENCV_GENERATE_PKGCONFIG=OFF",
    "-DCMAKE_INSTALL_PREFIX=$prefix"
)

# CMake picks the newest Visual Studio, 64-bit.
Invoke-Step { cmake -S $source -B $build @options }
Invoke-Step { cmake --build $build --config Release --parallel }
Invoke-Step { cmake --install $build --config Release }

Write-Host "OpenCV ${Version}: $prefix"
