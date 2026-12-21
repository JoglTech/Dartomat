# Shared, Qt-free code used by both the app and the detection: the board's
# geometry and the Dartomat line protocol (HIT, CAPABILITIES, ...).
project(DartomatCommon LANGUAGES CXX)

add_library(DartomatCommon STATIC
    board/BoardGeometry.cpp
    board/BoardGeometry.h
    board/Ring.h
    protocol/DartShorthand.cpp
    protocol/DartShorthand.h
    protocol/DartomatProtocol.cpp
    protocol/DartomatProtocol.h
    protocol/DeviceMessage.cpp
    protocol/DeviceMessage.h
    protocol/DeviceCapabilities.h
)

target_include_directories(DartomatCommon PUBLIC
    ${PROJECT_SOURCE_DIR}
)

if(DARTOMAT_BUILD_TESTS)
    add_subdirectory(tests)
endif()
