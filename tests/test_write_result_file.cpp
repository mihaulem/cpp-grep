#include "catch.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../include/output_data.hpp"
#include "../include/types.hpp"
#include "temp_utils.hpp"

// Helper – read whole file
static std::string read_file(const std::string& path)
{
    std::ifstream f(path);
    REQUIRE(f.is_open());
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

TEST_CASE("write_data_to_result_file: empty results prints 'No matches found.'")
{
    TempFile tmp("test_result_empty.txt");

    SearchResults results;

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string text = read_file(tmp.path);

    REQUIRE(text == "No matches found.\n");
}

TEST_CASE("write_data_to_result_file: single file, single match")
{
    TempFile tmp("test_result_single.txt");

    SearchResults results = {{"a.txt", {{12, "hello world"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("In file: a.txt") != std::string::npos);
    REQUIRE(t.find("  Line 12: hello world") != std::string::npos);
    REQUIRE(t.find("--------------------------------") != std::string::npos);
}

TEST_CASE("write_data_to_result_file: multiple files sorted by match count descending")
{
    TempFile tmp("test_result_sorted.txt");

    SearchResults results = {{"b.txt", {{1, "aaa"}, {2, "bbb"}}}, {"a.txt", {{10, "xxx"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string t = read_file(tmp.path);

    // b.txt first (2 matches), then a.txt (1 match)
    size_t pos_b = t.find("In file: b.txt");
    size_t pos_a = t.find("In file: a.txt");

    REQUIRE(pos_b != std::string::npos);
    REQUIRE(pos_a != std::string::npos);
    REQUIRE(pos_b < pos_a);

    REQUIRE(t.find("  Line 1: aaa") != std::string::npos);
    REQUIRE(t.find("  Line 2: bbb") != std::string::npos);

    REQUIRE(t.find("  Line 10: xxx") != std::string::npos);
}

TEST_CASE("write_data_to_result_file: supports UTF-8 and special characters")
{
    TempFile tmp("test_result_utf8.txt");

    SearchResults results = {{"utf8.txt", {{5, "привіт світ"}, {10, "\t tabbed line"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("привіт світ") != std::string::npos);
    REQUIRE(t.find("tabbed line") != std::string::npos);
}

TEST_CASE("write_data_to_result_file: multiple matches inside one file formatted correctly")
{
    TempFile tmp("test_result_multi_matches.txt");

    SearchResults results = {{"multi.txt", {{3, "alpha"}, {50, "beta"}, {51, "gamma"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("In file: multi.txt") != std::string::npos);
    REQUIRE(t.find("  Line 3: alpha") != std::string::npos);
    REQUIRE(t.find("  Line 50: beta") != std::string::npos);
    REQUIRE(t.find("  Line 51: gamma") != std::string::npos);
    REQUIRE(t.find("--------------------------------") != std::string::npos);
}
