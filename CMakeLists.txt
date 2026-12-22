cmake_minimum_required(VERSION 4.5)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" _mtest_raw_version)
string(STRIP "${_mtest_raw_version}" MTEST_VERSION_STRING)
if(NOT MTEST_VERSION_STRING MATCHES "^(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)$")
    message(FATAL_ERROR
        "Invalid VERSION file '${CMAKE_CURRENT_SOURCE_DIR}/VERSION': '${MTEST_VERSION_STRING}'. "
        "Expected strict SemVer MAJOR.MINOR.PATCH format (e.g., 0.1.0)."
    )
endif()

project(mtest
    VERSION "${MTEST_VERSION_STRING}"
    DESCRIPTION "POSIX-first C++23 module testing library for CMake"
    LANGUAGES CXX
)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/VERSION"
)

# Fail fast on unsupported generators and POSIX toolchains for CMake 4.5+ `import std;`.
if(NOT CMAKE_GENERATOR MATCHES "^Ninja")
    message(FATAL_ERROR
        "mtest requires a Ninja generator (Ninja or Ninja Multi-Config) for CMake 4.5+ `import std;` support. "
        "Current generator: '${CMAKE_GENERATOR}'."
    )
endif()

if(NOT UNIX)
    message(FATAL_ERROR "mtest v${PROJECT_VERSION} currently supports POSIX platforms only.")
endif()

if(APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16)
    message(FATAL_ERROR "GCC on macOS requires version 16+ for CMake 4.5 `import std;` support.")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 15)
    message(FATAL_ERROR "GCC on POSIX requires version 15+ for `import std;` support.")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 18.1.2)
    message(FATAL_ERROR "Clang requires version 18.1.2+ for `import std;` support.")
endif()

# Guard global settings so FetchContent / add_subdirectory parents are never mutated.
if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
	set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_CXX_SCAN_FOR_MODULES ON)
    include(CTest)
endif()

include(GNUInstallDirs)

option(MTEST_BUILD_TESTS "Build the mtest self-test suite" "${PROJECT_IS_TOP_LEVEL}")
option(MTEST_INSTALL "Enable install rules for mtest" "${PROJECT_IS_TOP_LEVEL}")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(MtestDiscovery)
include(MtestHelpers)

set(MTEST_GENERATED_SRC_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/src")
set(MTEST_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/include")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/mtest-version.cppm.in"
    "${MTEST_GENERATED_SRC_DIR}/mtest-version.cppm"
    @ONLY
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/include/mtest/version.hpp.in"
    "${MTEST_GENERATED_INCLUDE_DIR}/mtest/version.hpp"
    @ONLY
)

add_library(mtest STATIC)
add_library(mtest::mtest ALIAS mtest)

target_sources(mtest
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS src "${MTEST_GENERATED_SRC_DIR}"
        FILES
            src/mtest.cppm
            "${MTEST_GENERATED_SRC_DIR}/mtest-version.cppm"
            src/mtest-types.cppm
            src/mtest-format.cppm
            src/mtest-context.cppm
            src/mtest-matchers.cppm
            src/mtest-expr.cppm
            src/mtest-assertions.cppm
            src/mtest-registry.cppm
            src/mtest-reporters.cppm
            src/mtest-runner.cppm
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include "${MTEST_GENERATED_INCLUDE_DIR}"
        FILES
            include/mtest/macros.hpp
            "${MTEST_GENERATED_INCLUDE_DIR}/mtest/version.hpp"
    PRIVATE
        FILE_SET mtest_internal_modules
        TYPE CXX_MODULES
        BASE_DIRS src
        FILES
            src/mtest-platform.cppm
    PRIVATE
        src/mtest-platform_posix.cpp
        src/mtest-reporters_impl.cpp
        src/mtest-runner_impl.cpp
)

target_compile_features(mtest PUBLIC cxx_std_23)
set_target_properties(mtest PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_SCAN_FOR_MODULES ON
    EXPORT_NAME mtest
)

add_library(mtest_main STATIC src/mtest_main.cpp)
add_library(mtest::main ALIAS mtest_main)

target_link_libraries(mtest_main PUBLIC mtest::mtest)
target_compile_features(mtest_main PUBLIC cxx_std_23)
set_target_properties(mtest_main PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_SCAN_FOR_MODULES ON
    EXPORT_NAME main
)

if(MTEST_BUILD_TESTS AND BUILD_TESTING)
    add_subdirectory(tests)
endif()

if(MTEST_INSTALL)
    include(CMakePackageConfigHelpers)

    install(TARGETS mtest mtest_main
        EXPORT mtestTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        FILE_SET CXX_MODULES DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/mtest/cxx-modules"
        FILE_SET HEADERS DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )

    install(EXPORT mtestTargets
        FILE mtestTargets.cmake
        NAMESPACE mtest::
        CXX_MODULES_DIRECTORY cxx-modules
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/mtest"
    )

    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/mtestConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/mtestConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/mtest"
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/mtestConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SemanticVersion
    )

    install(FILES
        cmake/MtestHelpers.cmake
        cmake/MtestDiscovery.cmake
        cmake/MtestDiscoverScript.cmake
        "${CMAKE_CURRENT_BINARY_DIR}/mtestConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/mtestConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/mtest"
    )
endif()
