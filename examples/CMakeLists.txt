cmake_minimum_required(VERSION 4.5)

project(mtest_examples VERSION 0.1.0 LANGUAGES CXX)

if(NOT CMAKE_GENERATOR MATCHES "^Ninja")
    message(FATAL_ERROR "mtest_examples requires a Ninja generator for CMake 4.5+ `import std;` support.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

include(CTest)
find_package(mtest CONFIG REQUIRED)

add_subdirectory(assertions)
add_subdirectory(suites_and_hooks)
add_subdirectory(fixtures)
add_subdirectory(sections)
add_subdirectory(parameterized)
add_subdirectory(typed)
add_subdirectory(constexpr)
add_subdirectory(matchers)
