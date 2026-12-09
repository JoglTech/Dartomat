# Built from the top-level CMakeLists.txt in the repository root.
project(DartomatApp
    VERSION 0.1.0
    DESCRIPTION "Dart scoring app for X01 games with an optional Bluetooth scoring board"
    LANGUAGES CXX
)

add_subdirectory(core)
add_subdirectory(device)
add_subdirectory(storage)
add_subdirectory(app)

if(DARTOMAT_BUILD_TESTS)
    add_subdirectory(tests)
endif()
