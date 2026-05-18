#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <string>


#include "../include/output_data.hpp"
#include "../include/types.hpp"
#include "temp_utils.hpp"

// Helper – read whole file
static std::string read_file(const std::string& path)
{
    std::ifstream file(path);
    REQUIRE(file.is_open());
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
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

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("In file: a.txt") != std::string::npos);
    REQUIRE(content.find("  Line 12: hello world") != std::string::npos);
    REQUIRE(content.find("--------------------------------") != std::string::npos);
}

TEST_CASE("write_data_to_result_file: multiple files sorted by match count descending")
{
    TempFile tmp("test_result_sorted.txt");

    SearchResults results = {{"b.txt", {{1, "aaa"}, {2, "bbb"}}}, {"a.txt", {{10, "xxx"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string content = read_file(tmp.path);

    // b.txt first (2 matches), then a.txt (1 match)
    size_t pos_b = content.find("In file: b.txt");
    size_t pos_a = content.find("In file: a.txt");
    REQUIRE(pos_b != std::string::npos);
    REQUIRE(pos_a != std::string::npos);
    REQUIRE(pos_b < pos_a);

    REQUIRE(content.find("  Line 1: aaa") != std::string::npos);
    REQUIRE(content.find("  Line 2: bbb") != std::string::npos);

    REQUIRE(content.find("  Line 10: xxx") != std::string::npos);
}

TEST_CASE("write_data_to_result_file: equal match counts are sorted by filename")
{
    TempFile tmp("test_result_sorted_tie.txt");

    SearchResults results = {{"z.txt", {{1, "z"}}}, {"a.txt", {{1, "a"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string content = read_file(tmp.path);
    size_t pos_a = content.find("In file: a.txt");
    size_t pos_z = content.find("In file: z.txt");

    REQUIRE(pos_a != std::string::npos);
    REQUIRE(pos_z != std::string::npos);
    REQUIRE(pos_a < pos_z);
}

TEST_CASE("write_data_to_result_file: supports UTF-8 and special characters")
{
    TempFile tmp("test_result_utf8.txt");

    SearchResults results = {{"utf8.txt", {{5, "привіт світ"}, {10, "\t tabbed line"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("привіт світ") != std::string::npos);
    REQUIRE(content.find("tabbed line") != std::string::npos);
}

TEST_CASE("write_data_to_result_file: multiple matches inside one file formatted correctly")
{
    TempFile tmp("test_result_multi_matches.txt");

    SearchResults results = {{"multi.txt", {{3, "alpha"}, {50, "beta"}, {51, "gamma"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_result_file(out, results);
    }

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("In file: multi.txt") != std::string::npos);
    REQUIRE(content.find("  Line 3: alpha") != std::string::npos);
    REQUIRE(content.find("  Line 50: beta") != std::string::npos);
    REQUIRE(content.find("  Line 51: gamma") != std::string::npos);
    REQUIRE(content.find("--------------------------------") != std::string::npos);
}
