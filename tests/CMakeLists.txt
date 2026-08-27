# DartomatTests - Unit tests for the project
enable_testing()

add_executable(test_game test_game.cpp)
target_include_directories(test_game PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../core)
target_link_libraries(test_game PRIVATE DartomatCore)
target_compile_features(test_game PUBLIC cxx_std_20)
add_test(NAME test_game COMMAND test_game)

add_executable(test_protocol test_protocol.cpp)
target_include_directories(test_protocol PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../core)
target_link_libraries(test_protocol PRIVATE DartomatCore)
target_compile_features(test_protocol PUBLIC cxx_std_20)
add_test(NAME test_protocol COMMAND test_protocol)
