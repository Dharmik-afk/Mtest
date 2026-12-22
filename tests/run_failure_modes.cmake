if(NOT DEFINED FAILURE_EXE OR NOT DEFINED UNIT_EXE OR NOT DEFINED WORK_DIR OR NOT DEFINED EXPECTED_VERSION)
    message(FATAL_ERROR "run_failure_modes.cmake requires FAILURE_EXE, UNIT_EXE, WORK_DIR, and EXPECTED_VERSION")
endif()

# 1. Failing EXPECT continues and exits 1 with expanded expression diagnostics
execute_process(
    COMMAND "${FAILURE_EXE}" "--exact=failure_modes::expect_failure_continues" "--color=never"
    RESULT_VARIABLE r1
    OUTPUT_VARIABLE o1
    ERROR_VARIABLE e1
)
if(NOT r1 EQUAL 1)
    message(FATAL_ERROR "Expected exit 1 for expect_failure_continues, got ${r1}\n${o1}\n${e1}")
endif()
if(NOT o1 MATCHES "with value : 2 == 3" OR NOT o1 MATCHES "with value : 4 == 5")
    message(FATAL_ERROR "Missing expected expanded values in output:\n${o1}")
endif()

# 2. Failing REQUIRE aborts early before subsequent MTEST_FAIL
execute_process(
    COMMAND "${FAILURE_EXE}" "--exact=failure_modes::require_aborts_early" "--color=never"
    RESULT_VARIABLE r2
    OUTPUT_VARIABLE o2
    ERROR_VARIABLE e2
)
if(NOT r2 EQUAL 1)
    message(FATAL_ERROR "Expected exit 1 for require_aborts_early, got ${r2}")
endif()
if(o2 MATCHES "must not reach after require")
    message(FATAL_ERROR "REQUIRE did not abort test body early:\n${o2}")
endif()

# 3. Missing exception & uncaught exception exit 1
execute_process(
    COMMAND "${FAILURE_EXE}" "--exact=failure_modes::missing_exception_fails" "--color=never"
    RESULT_VARIABLE r3
    OUTPUT_VARIABLE o3
)
if(NOT r3 EQUAL 1 OR NOT o3 MATCHES "no exception thrown")
    message(FATAL_ERROR "missing_exception_fails check failed (rc=${r3}):\n${o3}")
endif()

execute_process(
    COMMAND "${FAILURE_EXE}" "--exact=failure_modes::uncaught_exception_fails" "--color=never"
    RESULT_VARIABLE r4
    OUTPUT_VARIABLE o4
)
if(NOT r4 EQUAL 1 OR NOT o4 MATCHES "boom")
    message(FATAL_ERROR "uncaught_exception_fails check failed (rc=${r4}):\n${o4}")
endif()

# 4. --ctest-skip-exit returns 77 when all executed tests are skipped
execute_process(
    COMMAND "${FAILURE_EXE}" "--exact=failure_modes::only_skipped" "--ctest-skip-exit" "--color=never"
    RESULT_VARIABLE r5
    OUTPUT_VARIABLE o5
)
if(NOT r5 EQUAL 77)
    message(FATAL_ERROR "Expected exit 77 for --ctest-skip-exit, got ${r5}\n${o5}")
endif()

# 5. Invalid CLI flag returns exit 2
execute_process(
    COMMAND "${FAILURE_EXE}" "--does-not-exist"
    RESULT_VARIABLE r6
    OUTPUT_VARIABLE o6
    ERROR_VARIABLE e6
)
if(NOT r6 EQUAL 2)
    message(FATAL_ERROR "Expected exit 2 for invalid CLI option, got ${r6}")
endif()

# 6. POSIX async-signal-safe crash handler prints [CRASH] signal ... in test: ...
execute_process(
    COMMAND "${FAILURE_EXE}" "--exact=failure_modes::abort_crash" "--color=never"
    RESULT_VARIABLE r7
    OUTPUT_VARIABLE o7
    ERROR_VARIABLE e7
)
if(r7 EQUAL 0)
    message(FATAL_ERROR "Expected non-zero termination for abort_crash")
endif()
if(NOT e7 MATCHES "\\[CRASH\\] signal [0-9]+ in test: failure_modes::abort_crash")
    message(FATAL_ERROR "Missing crash diagnostic on stderr (rc=${r7}):\n${e7}")
endif()

# 7. --fail-fast stops after the first failing test
execute_process(
    COMMAND "${FAILURE_EXE}" "--tag=fail" "--fail-fast" "--color=never"
    RESULT_VARIABLE r8
    OUTPUT_VARIABLE o8
)
if(NOT r8 EQUAL 1 OR NOT o8 MATCHES "1 test ran")
    message(FATAL_ERROR "Expected --fail-fast to stop after 1 test (rc=${r8}):\n${o8}")
endif()

# 8. Structured reporters (JSON, JUnit XML, TAP) and --output + --shuffle --seed
set(_json_out "${WORK_DIR}/report.json")
set(_junit_out "${WORK_DIR}/report.xml")
execute_process(
    COMMAND "${UNIT_EXE}" "--reporter=json" "--output=${_json_out}" "--tag=smoke"
    RESULT_VARIABLE r9
    ERROR_VARIABLE e9
)
if(NOT r9 EQUAL 0 OR NOT EXISTS "${_json_out}")
    message(FATAL_ERROR "JSON reporter failed (rc=${r9}): ${e9}")
endif()
file(READ "${_json_out}" _json_txt)
string(JSON _sum_failed GET "${_json_txt}" "summary" "failed")
if(NOT _sum_failed EQUAL 0)
    message(FATAL_ERROR "JSON summary.failed expected 0, got ${_sum_failed}")
endif()
string(JSON _json_ver GET "${_json_txt}" "version")
if(NOT _json_ver STREQUAL "${EXPECTED_VERSION}")
    message(FATAL_ERROR "JSON version expected '${EXPECTED_VERSION}', got '${_json_ver}'")
endif()

execute_process(
    COMMAND "${UNIT_EXE}" "--version"
    RESULT_VARIABLE r_ver
    OUTPUT_VARIABLE o_ver
    ERROR_VARIABLE e_ver
)
string(STRIP "${o_ver}" o_ver_trimmed)
if(NOT r_ver EQUAL 0 OR NOT o_ver_trimmed STREQUAL "mtest ${EXPECTED_VERSION}")
    message(FATAL_ERROR "--version expected 'mtest ${EXPECTED_VERSION}' (rc=${r_ver}), got '${o_ver_trimmed}'\n${e_ver}")
endif()

execute_process(
    COMMAND "${UNIT_EXE}" "--reporter=junit" "--output=${_junit_out}" "--exclude-tag=skip_demo"
    RESULT_VARIABLE r10
    ERROR_VARIABLE e10
)
if(NOT r10 EQUAL 0 OR NOT EXISTS "${_junit_out}")
    message(FATAL_ERROR "JUnit reporter failed (rc=${r10}): ${e10}")
endif()
file(READ "${_junit_out}" _junit_txt)
if(NOT _junit_txt MATCHES "<testsuites " OR NOT _junit_txt MATCHES "timestamp=\"20")
    message(FATAL_ERROR "JUnit XML invalid:\n${_junit_txt}")
endif()

execute_process(
    COMMAND "${UNIT_EXE}" "--reporter=tap" "--shuffle" "--seed=42" "--exclude-tag=skip_demo"
    RESULT_VARIABLE r11
    OUTPUT_VARIABLE o11
)
if(NOT r11 EQUAL 0 OR NOT o11 MATCHES "^TAP version 14")
    message(FATAL_ERROR "TAP reporter failed (rc=${r11}):\n${o11}")
endif()
