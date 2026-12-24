add_executable(dartomat-benchmark main.cpp)

target_link_libraries(dartomat-benchmark PRIVATE
    DartomatDetection
)
