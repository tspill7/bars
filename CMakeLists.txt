cmake_minimum_required(VERSION 3.21)

project(Bars VERSION 0.1.0 DESCRIPTION "Broadcast test card generator" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Svg)
qt_standard_project_setup()

option(BARS_BUILD_TESTS "Build the accuracy tests" ON)

add_subdirectory(src/core)
add_subdirectory(src/app)

if(BARS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
