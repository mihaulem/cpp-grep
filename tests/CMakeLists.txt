include(CTest)

add_executable(unit_tests
    test_scan_dir.cpp
    test_collect_file_paths.cpp
    test_process_file.cpp
    test_process_files_with_thread_pool.cpp
    test_write_result_file.cpp
    test_write_log_file.cpp
    test_read_cmdline_parameters.cpp
)

target_link_libraries(unit_tests PRIVATE cppgrep_lib Catch2::Catch2WithMain)
add_test(NAME unit_tests COMMAND unit_tests)

add_executable(integration_tests
    test_integration.cpp
)

target_link_libraries(integration_tests PRIVATE cppgrep_lib Catch2::Catch2WithMain)
add_test(NAME integration_tests COMMAND integration_tests)