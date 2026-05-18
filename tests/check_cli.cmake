if(NOT DEFINED CPP_GREP_EXE)
    message(FATAL_ERROR "CPP_GREP_EXE is required")
endif()

if(NOT DEFINED CASE)
    message(FATAL_ERROR "CASE is required")
endif()

if(NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "SOURCE_DIR is required")
endif()

if(NOT DEFINED BINARY_DIR)
    message(FATAL_ERROR "BINARY_DIR is required")
endif()

function(run_expect_failure)
    execute_process(
        COMMAND "${CPP_GREP_EXE}" ${ARGN}
        RESULT_VARIABLE exit_code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr
    )

    set(output "${stdout}${stderr}")

    if(exit_code EQUAL 0)
        message(FATAL_ERROR "Expected command to fail, but it exited with 0. Output:\n${output}")
    endif()

    foreach(expected_regex IN LISTS EXPECTED_REGEXES)
        if(NOT output MATCHES "${expected_regex}")
            message(FATAL_ERROR "Expected output to match '${expected_regex}', got:\n${output}")
        endif()
    endforeach()

    message(STATUS "Observed expected failure for ${CASE}:\n${output}")
endfunction()

if(CASE STREQUAL "missing_pattern")
    set(EXPECTED_REGEXES
        "Error \\(-100\\): Pattern not provided[.]"
        "Use --help for usage[.]"
    )
    run_expect_failure("--dir" "${SOURCE_DIR}")
elseif(CASE STREQUAL "invalid_result_file")
    set(missing_dir "${BINARY_DIR}/missing-output-dir")
    file(REMOVE_RECURSE "${missing_dir}")
    set(EXPECTED_REGEXES "Error: could not open file: .*grep[.]txt")
    run_expect_failure(
        "hello"
        "--dir" "${SOURCE_DIR}/src"
        "--result-file" "${missing_dir}/grep.txt"
        "--log-file" "${BINARY_DIR}/grep_cli_invalid_result.log"
    )
elseif(CASE STREQUAL "dir_is_file")
    set(input_file "${BINARY_DIR}/cli-dir-is-file.txt")
    file(WRITE "${input_file}" "not a directory\n")
    set(EXPECTED_REGEXES
        "Error \\(-100\\): Path is not a directory:"
        "Use --help for usage[.]"
    )
    run_expect_failure("hello" "--dir" "${input_file}")
else()
    message(FATAL_ERROR "Unknown CASE: ${CASE}")
endif()
