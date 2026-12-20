mtest_add_test_executable(mtest_unit_tests
    MODULE_SOURCES
        sample_math.cppm
        test_gmf_module.cppm
    SOURCES
        test_module_api.cpp
        test_macros.cpp
        test_sections_fixtures.cpp
        test_constexpr.cpp
        test_parameterized.cpp
        test_matchers.cpp
)

mtest_add_test_executable(mtest_failure_modes
    NO_MAIN
    NO_DISCOVER
    SOURCES
        test_failure_modes.cpp
)

add_test(
    NAME mtest_diagnostics::failure_modes_and_reporters
    COMMAND "${CMAKE_COMMAND}"
        "-DFAILURE_EXE=$<TARGET_FILE:mtest_failure_modes>"
        "-DUNIT_EXE=$<TARGET_FILE:mtest_unit_tests>"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/run_failure_modes.cmake"
)

add_executable(mtest_compile_fail_constexpr EXCLUDE_FROM_ALL
    compile_fail/constexpr_fail.cpp
)
target_link_libraries(mtest_compile_fail_constexpr PRIVATE mtest::main)
target_compile_features(mtest_compile_fail_constexpr PRIVATE cxx_std_23)
set_target_properties(mtest_compile_fail_constexpr PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_SCAN_FOR_MODULES ON
)

add_test(
    NAME mtest_compile_fail::constexpr_assertion_failed
    COMMAND "${CMAKE_COMMAND}"
        "-DBINARY_DIR=${CMAKE_BINARY_DIR}"
        "-DTARGET=mtest_compile_fail_constexpr"
        "-DEXPECTED_REGEX=constexpr_assertion_failed"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/run_compile_fail.cmake"
)
