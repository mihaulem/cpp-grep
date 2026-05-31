#include <catch2/catch_test_macros.hpp>

#include "../include/output_data.hpp"

#include <sstream>

TEST_CASE("print_output_to_cmd: prints phase timing lines")
{
    const ProgramSummary summary{
        .searched_files = 10,
        .matched_files = 4,
        .matched_patterns = 9,
        .elapsed_ms = 42,
        .scan_ms = 5,
        .search_ms = 30,
        .result_write_ms = 4,
        .log_write_ms = 3,
        .used_threads = 2,
        .result_file = "result.txt",
        .log_file = "log.txt",
    };

    std::ostringstream captured;
    auto* old_buffer = std::cout.rdbuf(captured.rdbuf());

    print_output_to_cmd(summary);

    std::cout.rdbuf(old_buffer);

    const std::string output = captured.str();
    REQUIRE(output.find("Patterns count:     9") != std::string::npos);
    REQUIRE(output.find("Used threads:       2") != std::string::npos);
    REQUIRE(output.find("Scan time:          5 ms") != std::string::npos);
    REQUIRE(output.find("Search time:        30 ms") != std::string::npos);
    REQUIRE(output.find("Result write time:  4 ms") != std::string::npos);
    REQUIRE(output.find("Log write time:     3 ms") != std::string::npos);
}
