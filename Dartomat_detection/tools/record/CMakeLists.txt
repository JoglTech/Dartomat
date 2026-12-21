add_executable(dartomat-record main.cpp)

target_link_libraries(dartomat-record PRIVATE
    DartomatDetectionHost
)
