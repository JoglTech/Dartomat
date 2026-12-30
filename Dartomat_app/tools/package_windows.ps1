# Builds the Windows version of the app: a folder with Dartomat.exe and the
# Qt it needs, zipped, plus an installer if Inno Setup 6 is installed.
#
#   powershell -ExecutionPolicy Bypass -File Dartomat_app\tools\package_windows.ps1 [-QtDir <path>] [-OpenCVDir <path>]
#
# Result: build-windows\packages\Dartomat-<version>-windows-x64.zip (unpack
# anywhere, start bin\Dartomat.exe) and, with Inno Setup, the matching
# Setup .exe (installs into Program Files, Start menu entry, uninstaller).
#
# Needs:
#   - Visual Studio 2022 or later with "Desktop development with C++"
#     (brings CMake too)
#   - Qt 6.11.1 for MSVC 2022 64-bit with the Qt Bluetooth, Multimedia and
#     TextToSpeech modules (the last two for sound; optional), by default
#     in C:\Qt\6.11.1\msvc2022_64 -- from the Qt Online Installer, or:
#       pip install aqtinstall
#       aqt install-qt windows desktop 6.11.1 win64_msvc2022_64 -m qtconnectivity qtmultimedia qtspeech -O C:\Qt
#   - optional: Inno Setup 6 (https://jrsoftware.org/isinfo.php) for the
#     installer
#
# The app can also detect the darts itself with cameras connected to the PC
# (all-in-one mode, switched on in its settings). For that the small OpenCV
# of Dartomat_detection\setup\build_opencv.ps1 is linked into the .exe; it
# is built first if build-deps\opencv doesn't have it yet (takes a few
# minutes; or pass -OpenCVDir).
#
# The .exe is not signed, so Windows SmartScreen warns when it is started
# the first time ("More info" > "Run anyway").
param(
    [string]$QtDir = "C:\Qt\6.11.1\msvc2022_64",
    [string]$OpenCVDir = ""
)
$ErrorActionPreference = "Stop"

$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$build = Join-Path $root "build-windows"
if (-not $OpenCVDir) {
    $OpenCVDir = Join-Path $root "build-deps\opencv"
    if (-not (Test-Path "$OpenCVDir\OpenCVConfig.cmake")) {
        & powershell -ExecutionPolicy Bypass -File (Join-Path $root "Dartomat_detection\setup\build_opencv.ps1")
        if ($LASTEXITCODE -ne 0) { throw "Building OpenCV failed" }
    }
}
if (-not (Test-Path "$OpenCVDir\OpenCVConfig.cmake")) {
    throw "No OpenCV in $OpenCVDir"
}
# A build folder made with an older layout of the libraries is started
# afresh: moc keeps code of files that moved to another library, and the link
# then fails ("unresolved external ... LocalDetection"). Raise the number
# whenever files move between libraries.
$layout = "2"
$stamp = Join-Path $build ".dartomat-layout"
if ((Test-Path $build) -and (-not (Test-Path $stamp) -or (Get-Content $stamp -Raw).Trim() -ne $layout)) {
    Remove-Item -Recurse -Force $build
}
New-Item -ItemType Directory -Force -Path $build | Out-Null
Set-Content -Path $stamp -Value $layout
$detectionArgs = @("-DDARTOMAT_WITH_LOCAL_DETECTION=ON", "-DOpenCV_DIR=$OpenCVDir", "-DOpenCV_STATIC=ON")

if (-not (Test-Path "$QtDir\lib\cmake\Qt6Bluetooth")) {
    throw "No Qt with the Bluetooth module in $QtDir -- pass -QtDir <path to msvc2022_64>"
}

function Invoke-Step([scriptblock]$Step) {
    & $Step
    if ($LASTEXITCODE -ne 0) { throw "Failed: $Step" }
}

# CMake picks the newest Visual Studio by itself.
Invoke-Step { cmake -S $root -B $build "-DCMAKE_PREFIX_PATH=$QtDir" -DDARTOMAT_BUILD_TESTS=OFF @detectionArgs }
Invoke-Step { cmake --build $build --config Release --parallel }

Push-Location $build
try {
    Invoke-Step { cpack -C Release }
} finally {
    Pop-Location
}

Write-Host "Packages:"
Get-ChildItem "$build\packages" -File | ForEach-Object { Write-Host "  $($_.FullName)" }
