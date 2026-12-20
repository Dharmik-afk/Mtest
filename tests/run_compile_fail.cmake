if(NOT DEFINED BINARY_DIR OR NOT DEFINED TARGET OR NOT DEFINED EXPECTED_REGEX)
    message(FATAL_ERROR "run_compile_fail.cmake requires BINARY_DIR, TARGET, and EXPECTED_REGEX")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${BINARY_DIR}" --target "${TARGET}"
    RESULT_VARIABLE _res
    OUTPUT_VARIABLE _out
    ERROR_VARIABLE _err
)

if(_res EQUAL 0)
    message(FATAL_ERROR "Expected '${TARGET}' to fail compilation, but it succeeded.")
endif()

set(_combined "${_out}\n${_err}")
if(NOT _combined MATCHES "${EXPECTED_REGEX}")
    message(FATAL_ERROR
        "Target '${TARGET}' failed to compile, but output did not match '${EXPECTED_REGEX}'.\n"
        "Captured output:\n${_combined}"
    )
endif()
