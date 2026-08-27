cmake_minimum_required(VERSION 3.21)

project(Dartomat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(DARTOMAT_BUILD_TESTS "Build the Dartomat test suite" ON)

add_subdirectory(core)
add_subdirectory(device)
add_subdirectory(storage)
add_subdirectory(app)

if(DARTOMAT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
