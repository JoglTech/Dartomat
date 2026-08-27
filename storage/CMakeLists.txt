# DartomatStorage - Storage library for persistence

add_library(DartomatStorage STATIC
    Database.cpp
    Database.hpp
)

target_include_directories(DartomatStorage PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(DartomatStorage PUBLIC DartomatCore)

target_compile_features(DartomatStorage PUBLIC cxx_std_20)
