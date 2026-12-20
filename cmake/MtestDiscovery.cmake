include_guard(GLOBAL)

set_property(GLOBAL PROPERTY _MTEST_DISCOVER_SCRIPT_PATH "${CMAKE_CURRENT_LIST_DIR}/MtestDiscoverScript.cmake")

function(mtest_discover_tests target)
    if(NOT TARGET "${target}")
        message(FATAL_ERROR "mtest_discover_tests: '${target}' is not a CMake target.")
    endif()

    set(options "")
    set(one_value_args
        TEST_PREFIX
        TEST_SUFFIX
        WORKING_DIRECTORY
        DISCOVERY_TIMEOUT
        DISCOVERY_MODE
    )
    set(multi_value_args
        EXTRA_ARGS
        PROPERTIES
    )
    cmake_parse_arguments(PARSE_ARGV 1 arg "${options}" "${one_value_args}" "${multi_value_args}")

    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "mtest_discover_tests: unexpected arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()

    if(NOT DEFINED arg_DISCOVERY_TIMEOUT OR arg_DISCOVERY_TIMEOUT STREQUAL "")
        set(arg_DISCOVERY_TIMEOUT 15)
    endif()

    if(NOT DEFINED arg_DISCOVERY_MODE OR arg_DISCOVERY_MODE STREQUAL "")
        set(arg_DISCOVERY_MODE "POST_BUILD")
    endif()

    if(NOT arg_DISCOVERY_MODE STREQUAL "POST_BUILD" AND NOT arg_DISCOVERY_MODE STREQUAL "PRE_TEST")
        message(FATAL_ERROR "mtest_discover_tests: DISCOVERY_MODE must be POST_BUILD or PRE_TEST (got '${arg_DISCOVERY_MODE}').")
    endif()

    if(NOT DEFINED arg_WORKING_DIRECTORY OR arg_WORKING_DIRECTORY STREQUAL "")
        set(arg_WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    endif()

    get_property(_discover_script GLOBAL PROPERTY _MTEST_DISCOVER_SCRIPT_PATH)
    if(NOT _discover_script OR NOT EXISTS "${_discover_script}")
        message(FATAL_ERROR "mtest_discover_tests: MtestDiscoverScript.cmake not found.")
    endif()

    set(_config_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_discover_cfg_$<CONFIG>.cmake")
    set(_tests_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_tests_$<CONFIG>.cmake")
    set(_wrapper_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_include_$<CONFIG>.cmake")

    # Serialize parameters into a per-config CMake script to avoid command-line quoting/semicolon hazards.
    string(CONFIGURE [=[
set(MTEST_CFG_EXECUTABLE "$<TARGET_FILE:@target@>")
set(MTEST_CFG_TARGET "@target@")
set(MTEST_CFG_OUTPUT_FILE "@_tests_file@")
set(MTEST_CFG_PREFIX [==[@arg_TEST_PREFIX@]==])
set(MTEST_CFG_SUFFIX [==[@arg_TEST_SUFFIX@]==])
set(MTEST_CFG_WORKING_DIRECTORY [==[@arg_WORKING_DIRECTORY@]==])
set(MTEST_CFG_TIMEOUT "@arg_DISCOVERY_TIMEOUT@")
set(MTEST_CFG_EXTRA_ARGS)
]=] _cfg_content @ONLY)

    foreach(_extra IN LISTS arg_EXTRA_ARGS)
        string(APPEND _cfg_content "list(APPEND MTEST_CFG_EXTRA_ARGS [==[${_extra}]==])\n")
    endforeach()

    string(APPEND _cfg_content "set(MTEST_CFG_PROPERTIES)\n")
    foreach(_prop IN LISTS arg_PROPERTIES)
        string(APPEND _cfg_content "list(APPEND MTEST_CFG_PROPERTIES [==[${_prop}]==])\n")
    endforeach()

    file(GENERATE OUTPUT "${_config_file}" CONTENT "${_cfg_content}")

    if(arg_DISCOVERY_MODE STREQUAL "POST_BUILD")
        add_custom_command(
            TARGET "${target}"
            POST_BUILD
            BYPRODUCTS "${_tests_file}"
            COMMAND "${CMAKE_COMMAND}"
                "-DCONFIG_FILE=${_config_file}"
                -P "${_discover_script}"
            COMMENT "Discovering mtest cases in ${target}"
            VERBATIM
        )

        file(GENERATE
            OUTPUT "${_wrapper_file}"
            CONTENT
"if(EXISTS \"${_tests_file}\")
    include(\"${_tests_file}\")
else()
    add_test(\"${target}_NOT_BUILT\" \"${CMAKE_COMMAND}\" -E echo \"mtest: target '${target}' is not built yet (missing ${_tests_file})\")
    set_tests_properties(\"${target}_NOT_BUILT\" PROPERTIES FAIL_REGULAR_EXPRESSION \"is not built yet\")
endif()
"
        )
    else()
        file(GENERATE
            OUTPUT "${_wrapper_file}"
            CONTENT
"if(EXISTS \"$<TARGET_FILE:${target}>\")
    execute_process(
        COMMAND \"${CMAKE_COMMAND}\" \"-DCONFIG_FILE=${_config_file}\" -P \"${_discover_script}\"
        RESULT_VARIABLE _mtest_pre_res
        OUTPUT_VARIABLE _mtest_pre_out
        ERROR_VARIABLE _mtest_pre_err
    )
    if(NOT _mtest_pre_res EQUAL 0)
        message(FATAL_ERROR \"mtest PRE_TEST discovery failed for '${target}':\n\${_mtest_pre_out}\n\${_mtest_pre_err}\")
    endif()
    include(\"${_tests_file}\")
else()
    add_test(\"${target}_NOT_BUILT\" \"${CMAKE_COMMAND}\" -E echo \"mtest: target '${target}' executable is not built yet ($<TARGET_FILE:${target}>)\")
    set_tests_properties(\"${target}_NOT_BUILT\" PROPERTIES FAIL_REGULAR_EXPRESSION \"is not built yet\")
endif()
"
        )
    endif()

    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${_wrapper_file}")
endfunction()
