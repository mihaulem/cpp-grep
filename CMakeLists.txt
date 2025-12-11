cmake_minimum_required(VERSION 3.16)
project(cpp_grep)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

# ----------------------
# Library with core code
# ----------------------
add_library(cppgrep_lib
    src/output_data.cpp
    src/read_parameters.cpp
    src/search_files.cpp
)

target_include_directories(cppgrep_lib
    PUBLIC
        include              # твій API
        third_party          # cxxopts знаходиться тут
)

find_package(Threads REQUIRED)
target_link_libraries(cppgrep_lib PUBLIC Threads::Threads)

# ----------------------
# Main executable
# ----------------------
add_executable(cpp-grep
    src/main.cpp
)

target_link_libraries(cpp-grep PRIVATE cppgrep_lib)

# ----------------------
# Tests
# ----------------------
add_executable(tests
    tests/tests_main.cpp
    tests/test_scan_dir.cpp
    tests/test_collect_file_paths.cpp
    tests/test_process_file.cpp
    tests/test_process_files_with_thread_pool.cpp
    tests/test_write_result_file.cpp
    tests/test_write_log_file.cpp
    tests/test_read_parameters.cpp
    tests/test_integration.cpp
)

target_include_directories(tests PRIVATE include)
target_include_directories(tests PRIVATE tests)

target_link_libraries(tests PRIVATE cppgrep_lib)

# --------------------------------------------------------
# TSan
# --------------------------------------------------------
option(ENABLE_TSAN "Enable ThreadSanitizer" OFF)

if(ENABLE_TSAN)
    message(STATUS "Building with ThreadSanitizer")

    set(SAN_FLAGS
        -fsanitize=thread
        -fno-omit-frame-pointer
        -g
    )

    # Library
    target_compile_options(cppgrep_lib PRIVATE ${SAN_FLAGS})
    target_link_options(cppgrep_lib PRIVATE -fsanitize=thread)

    # Executable
    target_compile_options(cpp-grep PRIVATE ${SAN_FLAGS})
    target_link_options(cpp-grep PRIVATE -fsanitize=thread)

    # Tests
    target_compile_options(tests PRIVATE ${SAN_FLAGS})
    target_link_options(tests PRIVATE -fsanitize=thread)
endif()


# -----------------------
# Register tests
# -----------------------
add_test(NAME all_tests COMMAND tests)
