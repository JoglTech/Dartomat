add_library(DartomatStorage STATIC
    Database.cpp
    Database.h
)

target_include_directories(DartomatStorage PUBLIC
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(DartomatStorage PUBLIC
    DartomatCore
)
