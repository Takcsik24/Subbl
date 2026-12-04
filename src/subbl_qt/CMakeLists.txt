# Standalone build of the Qt shell, used by the Windows CI job that produces a test zip.
# The main build is meson (see the top-level meson.build); keep the source lists in sync.
cmake_minimum_required(VERSION 3.16)
project(subbl_qt CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets)
add_executable(subbl WIN32 main.cpp main_window.cpp)
target_link_libraries(subbl PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
