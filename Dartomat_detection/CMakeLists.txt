# Built from the top-level CMakeLists.txt with -DDARTOMAT_BUILD_DETECTION=ON.
# The detection library, the Pi service and the calibration tool are added
# in Phase 1 (see PROJECT_PLAN.md); for now this holds the Phase 0 tools.
project(DartomatDetection LANGUAGES CXX)

add_subdirectory(tools/ble_check)
