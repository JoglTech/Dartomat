find_package(Qt6 REQUIRED COMPONENTS Core)

add_executable(test_game test_game.cpp)
target_link_libraries(test_game PRIVATE DartomatCore)
add_test(NAME test_game COMMAND test_game)

add_executable(test_protocol test_protocol.cpp)
target_link_libraries(test_protocol PRIVATE DartomatCore)
add_test(NAME test_protocol COMMAND test_protocol)

add_executable(test_scoring test_scoring.cpp)
target_link_libraries(test_scoring PRIVATE DartomatCore)
add_test(NAME test_scoring COMMAND test_scoring)

add_executable(test_storage test_storage.cpp)
target_link_libraries(test_storage PRIVATE DartomatStorage Qt6::Core)
add_test(NAME test_storage COMMAND test_storage)
