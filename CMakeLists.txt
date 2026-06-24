cmake_minimum_required(VERSION 3.16)
project(cpp_grep)

include(CTest)

if(BUILD_TESTING)
    include(FetchContent)

    FetchContent_Declare(
      Catch2
      GIT_REPOSITORY https://github.com/catchorg/Catch2.git
      GIT_TAG v3.5.4
      GIT_SHALLOW TRUE
    )

    FetchContent_MakeAvailable(Catch2)
endif()


set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "Export compile_commands.json")
set(CMAKE_CXX_EXTENSIONS OFF)


# ----------------------
# Library with core code
# ----------------------
add_library(cppgrep_lib
    src/output_data.cpp
    src/read_parameters.cpp
    src/search_files.cpp
)

target_include_directories(cppgrep_lib PUBLIC include third_party)
find_package(Threads REQUIRED)
target_link_libraries(cppgrep_lib PUBLIC Threads::Threads)

# ----------------------
# Main executable
# ----------------------
add_executable(cpp-grep src/main.cpp)
target_link_libraries(cpp-grep PRIVATE cppgrep_lib)

# disable clang-tidy only for Catch2 entry
set_source_files_properties(
    test_main.cpp
    PROPERTIES
    CXX_CLANG_TIDY ""
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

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

    set(SAN_TARGETS cppgrep_lib cpp-grep unit_tests integration_tests)

    # Apply flags to all relevant targets
    foreach(tgt IN LISTS SAN_TARGETS)
        if(TARGET ${tgt})
            target_compile_options(${tgt} PRIVATE ${SAN_FLAGS})
            # Link options must be a plain string for some CMake versions
            target_link_options(${tgt} PRIVATE ${SAN_FLAGS})
        endif()
    endforeach()
endif()

if(CMAKE_EXPORT_COMPILE_COMMANDS AND CMAKE_GENERATOR MATCHES "Ninja|Makefiles")
    add_custom_target(copy_compile_commands ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_BINARY_DIR}/compile_commands.json
                ${CMAKE_SOURCE_DIR}/compile_commands.json
        COMMENT "Copying compile_commands.json to source directory"
    )
endif()
