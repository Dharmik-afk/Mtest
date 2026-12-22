cmake_minimum_required(VERSION 4.5)

project(mtest_example_assertions VERSION 0.1.0 LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    if(NOT CMAKE_GENERATOR MATCHES "^Ninja")
        message(FATAL_ERROR "mtest_example_assertions requires a Ninja generator for CMake 4.5+ `import std;` support.")
    endif()

    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_CXX_SCAN_FOR_MODULES ON)

    include(CTest)
endif()

find_package(mtest CONFIG REQUIRED)

add_library(calc STATIC)
target_sources(calc
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
        FILES calc.cppm
)
target_compile_features(calc PUBLIC cxx_std_23)
set_target_properties(calc PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_SCAN_FOR_MODULES ON
)

mtest_add_test(assertions_example_tests assertions_test.cpp LIBS calc)
