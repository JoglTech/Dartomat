# Standalone helper project (not part of the app build): renders the icon
# SVG to PNG/ICO. Used by build_icons.sh.
cmake_minimum_required(VERSION 3.21)
project(DartomatIconTool LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
find_package(Qt6 REQUIRED COMPONENTS Gui Svg)
add_executable(render_icons render_icons.cpp)
target_link_libraries(render_icons PRIVATE Qt6::Gui Qt6::Svg)
