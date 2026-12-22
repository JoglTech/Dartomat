find_package(Qt6 REQUIRED COMPONENTS Core Sql)

add_library(DartomatStorage STATIC
    Database.cpp
    Database.h
    GameStatistics.cpp
    GameStatistics.h
)

target_include_directories(DartomatStorage PUBLIC
    ${PROJECT_SOURCE_DIR}
)

target_link_libraries(DartomatStorage PUBLIC
    DartomatCore
    Qt6::Core
    Qt6::Sql
)