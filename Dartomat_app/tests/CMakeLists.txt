find_package(Qt6 REQUIRED COMPONENTS Core)

add_executable(test_game test_game.cpp)
target_link_libraries(test_game PRIVATE DartomatCore)
add_test(NAME test_game COMMAND test_game)

add_executable(test_games test_games.cpp)
target_link_libraries(test_games PRIVATE DartomatCore)
add_test(NAME test_games COMMAND test_games)

add_executable(test_caller test_caller.cpp)
target_link_libraries(test_caller PRIVATE DartomatCore)
add_test(NAME test_caller COMMAND test_caller)

add_executable(test_zip_writer test_zip_writer.cpp)
target_link_libraries(test_zip_writer PRIVATE DartomatCore)
add_test(NAME test_zip_writer COMMAND test_zip_writer)

add_executable(test_tournament test_tournament.cpp)
target_link_libraries(test_tournament PRIVATE DartomatCore)
add_test(NAME test_tournament COMMAND test_tournament)

add_executable(test_scoring test_scoring.cpp)
target_link_libraries(test_scoring PRIVATE DartomatCore)
add_test(NAME test_scoring COMMAND test_scoring)

add_executable(test_storage test_storage.cpp)
target_link_libraries(test_storage PRIVATE DartomatStorage Qt6::Core)
add_test(NAME test_storage COMMAND test_storage)

add_executable(test_game_statistics test_game_statistics.cpp)
target_link_libraries(test_game_statistics PRIVATE DartomatStorage Qt6::Core)
add_test(NAME test_game_statistics COMMAND test_game_statistics)

# GameController is compiled straight into this test (the app itself is an
# executable, not a library). Qml is needed for QJSEngine/QQmlEngine used
# by its QML singleton factory, not for running any QML.
find_package(Qt6 REQUIRED COMPONENTS Qml)
add_executable(test_game_controller
    test_game_controller.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/GameController.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/GameController.h
)
set_target_properties(test_game_controller PROPERTIES AUTOMOC ON)
target_link_libraries(test_game_controller PRIVATE DartomatStorage Qt6::Core Qt6::Qml)
add_test(NAME test_game_controller COMMAND test_game_controller)

# Sounds and the caller, following the real GameController. Built without
# Qt Multimedia and TextToSpeech: it checks what would be played and said.
add_executable(test_sound_controller
    test_sound_controller.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/GameController.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/GameController.h
    ${PROJECT_SOURCE_DIR}/app/controllers/SoundController.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/SoundController.h
)
set_target_properties(test_sound_controller PROPERTIES AUTOMOC ON)
target_link_libraries(test_sound_controller PRIVATE DartomatStorage DartomatCore Qt6::Core Qt6::Qml)
add_test(NAME test_sound_controller COMMAND test_sound_controller)

# The diagnostics ZIP; compiled straight in like the GameController.
find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(test_diagnostics
    test_diagnostics.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/DiagnosticsController.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/DiagnosticsController.h
)
set_target_properties(test_diagnostics PROPERTIES AUTOMOC ON)
target_link_libraries(test_diagnostics PRIVATE DartomatCore Qt6::Core Qt6::Qml Qt6::Test)
add_test(NAME test_diagnostics COMMAND test_diagnostics)

# Tournaments played through the real GameController.
find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(test_tournament_controller
    test_tournament_controller.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/GameController.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/GameController.h
    ${PROJECT_SOURCE_DIR}/app/controllers/TournamentController.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/TournamentController.h
)
set_target_properties(test_tournament_controller PROPERTIES AUTOMOC ON)
target_link_libraries(test_tournament_controller PRIVATE DartomatStorage Qt6::Core Qt6::Qml Qt6::Test)
add_test(NAME test_tournament_controller COMMAND test_tournament_controller)

# DeviceManager with the simulated board only -- no Bluetooth hardware or
# OS permissions involved.
add_executable(test_device_manager test_device_manager.cpp TestWait.h)
target_link_libraries(test_device_manager PRIVATE DartomatDevice Qt6::Core)
add_test(NAME test_device_manager COMMAND test_device_manager)

# Board -> device -> game -> storage, wired like app/main.cpp.
add_executable(test_end_to_end
    test_end_to_end.cpp
    TestWait.h
    ${PROJECT_SOURCE_DIR}/app/controllers/GameController.cpp
    ${PROJECT_SOURCE_DIR}/app/controllers/GameController.h
)
set_target_properties(test_end_to_end PROPERTIES AUTOMOC ON)
target_link_libraries(test_end_to_end PRIVATE DartomatDevice DartomatStorage Qt6::Core Qt6::Qml)
add_test(NAME test_end_to_end COMMAND test_end_to_end)

# The detection inside the app, fed with a recording made from the
# detection's test pictures.
if(DARTOMAT_WITH_LOCAL_DETECTION)
    add_executable(test_local_detection test_local_detection.cpp TestWait.h)
    target_link_libraries(test_local_detection PRIVATE DartomatDevice Qt6::Core)
    target_compile_definitions(test_local_detection PRIVATE
        DARTOMAT_TEST_PICTURES="${CMAKE_SOURCE_DIR}/Dartomat_detection/tests/data/darts"
    )
    add_test(NAME test_local_detection COMMAND test_local_detection)
endif()
