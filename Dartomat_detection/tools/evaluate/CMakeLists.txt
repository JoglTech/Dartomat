add_executable(dartomat-evaluate main.cpp)

target_link_libraries(dartomat-evaluate PRIVATE
    DartomatDetection
)
