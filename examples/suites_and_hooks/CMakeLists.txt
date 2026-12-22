cmake_minimum_required(VERSION 4.5)

project(mtest_example_suites_and_hooks VERSION 0.1.0 LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    if(NOT CMAKE_GENERATOR MATCHES "^Ninja")
        message(FATAL_ERROR "mtest_example_suites_and_hooks requires a Ninja generator for CMake 4.5+ `import std;` support.")
    endif()

    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_CXX_SCAN_FOR_MODULES ON)

    include(CTest)
endif()

find_package(mtest CONFIG REQUIRED)

mtest_add_test(suites_hooks_example_tests
    session.cppm
    suites_and_hooks_test.cpp
)
