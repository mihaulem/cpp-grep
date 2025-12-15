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
target_compile_features(cppgrep_lib PUBLIC cxx_std_20)

# ----------------------
# Main executable
# ----------------------
add_executable(cpp-grep
    src/main.cpp
)

target_link_libraries(cpp-grep PRIVATE cppgrep_lib)
target_compile_features(cpp-grep PRIVATE cxx_std_20)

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
target_compile_features(tests PRIVATE cxx_std_20)

# --------------------------------------------------------
# Sanitizers support 
# --------------------------------------------------------
option(ENABLE_SANITIZERS "Enable sanitizers" OFF)
set(SANITIZER "" CACHE STRING "Which sanitizer: asan, ubsan, tsan")

if(ENABLE_SANITIZERS)
    message(STATUS "Sanitizers enabled: ${SANITIZER}")

    if(SANITIZER STREQUAL "asan")
        set(SAN_FLAGS 
            -fsanitize=address,undefined 
            -fno-omit-frame-pointer 
            -g 
            -O1)
    elseif(SANITIZER STREQUAL "ubsan")
        # UBSAN alone (undefined behavior)
        set(SAN_FLAGS 
            -fsanitize=undefined 
            -fno-sanitize-recover=undefined 
            -fno-omit-frame-pointer 
            -g 
            -O1)
    elseif(SANITIZER STREQUAL "tsan")
        set(SAN_FLAGS 
            -fsanitize=thread 
            -fno-omit-frame-pointer 
            -g 
            -O1)
    else()
        message(FATAL_ERROR "Unknown SANITIZER value: ${SANITIZER}. Use 'asan', 'ubsan' or 'tsan'.")
    endif()

    # Apply flags to all relevant targets
    foreach(tgt IN ITEMS cppgrep_lib cpp-grep tests)
        if(TARGET ${tgt})
            target_compile_options(${tgt} PRIVATE ${SAN_FLAGS})
            # Link options must be a plain string for some CMake versions
            target_link_options(${tgt} PRIVATE ${SAN_FLAGS})
        endif()
    endforeach()
endif()

if(CMAKE_EXPORT_COMPILE_COMMANDS)
    execute_process(
        COMMAND ${CMAKE_COMMAND} -E create_symlink
                ${CMAKE_BINARY_DIR}/compile_commands.json
                ${CMAKE_SOURCE_DIR}/compile_commands.json
    )
endif()

# -----------------------
# Register tests
# -----------------------
add_test(NAME all_tests COMMAND tests)
