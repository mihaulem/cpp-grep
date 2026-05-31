include(CTest)

add_executable(unit_tests
    test_scan_dir.cpp
    test_collect_file_paths.cpp
    test_process_file.cpp
    test_process_files_with_thread_pool.cpp
    test_write_result_file.cpp
    test_write_log_file.cpp
    test_print_output_to_cmd.cpp
    test_read_cmdline_parameters.cpp
)

target_link_libraries(unit_tests PRIVATE cppgrep_lib Catch2::Catch2WithMain)
add_test(NAME unit_tests COMMAND unit_tests)

add_executable(integration_tests
    test_integration.cpp
)

target_link_libraries(integration_tests PRIVATE cppgrep_lib Catch2::Catch2WithMain)
add_test(NAME integration_tests COMMAND integration_tests)

add_test(NAME cli_help COMMAND $<TARGET_FILE:cpp-grep> --help)

add_test(NAME cli_missing_pattern
         COMMAND ${CMAKE_COMMAND}
                 "-DCPP_GREP_EXE=$<TARGET_FILE:cpp-grep>"
                 "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
                 "-DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
                 "-DCASE=missing_pattern"
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/check_cli.cmake")

add_test(NAME cli_invalid_result_file
         COMMAND ${CMAKE_COMMAND}
                 "-DCPP_GREP_EXE=$<TARGET_FILE:cpp-grep>"
                 "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
                 "-DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
                 "-DCASE=invalid_result_file"
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/check_cli.cmake")

add_test(NAME cli_dir_is_file
         COMMAND ${CMAKE_COMMAND}
                 "-DCPP_GREP_EXE=$<TARGET_FILE:cpp-grep>"
                 "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
                 "-DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
                 "-DCASE=dir_is_file"
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/check_cli.cmake")
