include_guard(GLOBAL)

function(mtest_add_test_executable target)
    set(options NO_MAIN NO_DISCOVER)
    set(one_value_args WORKING_DIRECTORY TEST_PREFIX TEST_SUFFIX DISCOVERY_MODE)
    set(multi_value_args SOURCES MODULE_SOURCES LIBS EXTRA_ARGS PROPERTIES)
    cmake_parse_arguments(PARSE_ARGV 1 arg "${options}" "${one_value_args}" "${multi_value_args}")

    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "mtest_add_test_executable: unexpected arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()

    if(NOT arg_SOURCES AND NOT arg_MODULE_SOURCES)
        message(FATAL_ERROR "mtest_add_test_executable: '${target}' requires SOURCES and/or MODULE_SOURCES.")
    endif()

    add_executable("${target}")

    if(arg_SOURCES)
        target_sources("${target}" PRIVATE ${arg_SOURCES})
    endif()

    if(arg_MODULE_SOURCES)
        target_sources("${target}"
            PRIVATE
                FILE_SET CXX_MODULES
                FILES ${arg_MODULE_SOURCES}
        )
    endif()

    if(arg_NO_MAIN)
        target_link_libraries("${target}" PRIVATE mtest::mtest)
    else()
        target_link_libraries("${target}" PRIVATE mtest::main mtest::mtest)
    endif()

    if(arg_LIBS)
        target_link_libraries("${target}" PRIVATE ${arg_LIBS})
    endif()

    target_compile_features("${target}" PRIVATE cxx_std_23)
    set_target_properties("${target}" PROPERTIES
        CXX_EXTENSIONS OFF
        CXX_SCAN_FOR_MODULES ON
    )

    if(NOT arg_NO_DISCOVER)
        set(_disc_args)
        if(DEFINED arg_WORKING_DIRECTORY)
            list(APPEND _disc_args WORKING_DIRECTORY "${arg_WORKING_DIRECTORY}")
        endif()
        if(DEFINED arg_TEST_PREFIX)
            list(APPEND _disc_args TEST_PREFIX "${arg_TEST_PREFIX}")
        endif()
        if(DEFINED arg_TEST_SUFFIX)
            list(APPEND _disc_args TEST_SUFFIX "${arg_TEST_SUFFIX}")
        endif()
        if(DEFINED arg_DISCOVERY_MODE)
            list(APPEND _disc_args DISCOVERY_MODE "${arg_DISCOVERY_MODE}")
        endif()
        if(arg_EXTRA_ARGS)
            list(APPEND _disc_args EXTRA_ARGS ${arg_EXTRA_ARGS})
        endif()
        if(arg_PROPERTIES)
            list(APPEND _disc_args PROPERTIES ${arg_PROPERTIES})
        endif()
        mtest_discover_tests("${target}" ${_disc_args})
    endif()
endfunction()
