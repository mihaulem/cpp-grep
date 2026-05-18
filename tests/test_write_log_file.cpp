#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <string>

#include "../include/output_data.hpp"
#include "../include/types.hpp"
#include "temp_utils.hpp"

static std::string read_file(const std::string& path)
{
    std::ifstream file(path);
    REQUIRE(file.is_open());
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

TEST_CASE("write_data_to_log_file: empty logs produces only [THREAD LOGS] section")
{
    TempFile tmp("test_log_empty.txt");

    ErrorLogEntryList scan_errors;
    SearchRunResult run_res; // empty thread_logs, empty file_read_errors

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, run_res);
    }

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("[SCAN ERRORS]") == std::string::npos);
    REQUIRE(content.find("[FILE READ ERRORS]") == std::string::npos);
    REQUIRE(content.find("[THREAD LOGS]") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: prints scan errors section")
{
    TempFile tmp("test_log_scan.txt");

    ErrorLogEntryList scan_errors = {{-3, "iteration failure"}, {-4, "status failure"}};

    SearchRunResult run_res;

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, run_res);
    }

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("[SCAN ERRORS]") != std::string::npos);
    REQUIRE(content.find("(-3) iteration failure") != std::string::npos);
    REQUIRE(content.find("(-4) status failure") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: prints file read errors section")
{
    TempFile tmp("test_log_file_read.txt");

    ErrorLogEntryList scan_errors;

    SearchRunResult run_res;
    run_res.file_read_errors = {{-7, "cannot open"}, {-6, "permission denied"}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, run_res);
    }

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("[FILE READ ERRORS]") != std::string::npos);
    REQUIRE(content.find("(-7) cannot open") != std::string::npos);
    REQUIRE(content.find("(-6) permission denied") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: prints thread logs for single thread")
{
    TempFile tmp("test_log_thread_single.txt");

    ErrorLogEntryList scan_errors;

    SearchRunResult run_res;
    run_res.thread_logs = {{0, {{5, "a.txt"}, {2, "b.txt"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, run_res);
    }

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("[THREAD LOGS]") != std::string::npos);
    REQUIRE(content.find("[Worker 0]") != std::string::npos);
    REQUIRE(content.find("5 matches in: a.txt") != std::string::npos);
    REQUIRE(content.find("2 matches in: b.txt") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: prints thread logs for multiple threads")
{
    TempFile tmp("test_log_thread_multi.txt");

    ErrorLogEntryList scan_errors;

    SearchRunResult run_res;
    run_res.thread_logs = {{1, {{1, "f1.txt"}}}, {2, {{3, "f2.txt"}, {7, "f3.txt"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, run_res);
    }

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("[Worker 1]") != std::string::npos);
    REQUIRE(content.find("1 matches in: f1.txt") != std::string::npos);

    REQUIRE(content.find("[Worker 2]") != std::string::npos);
    REQUIRE(content.find("3 matches in: f2.txt") != std::string::npos);
    REQUIRE(content.find("7 matches in: f3.txt") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: sorts thread groups by id")
{
    TempFile tmp("test_log_thread_sorted_groups.txt");

    SearchRunResult run_res;
    run_res.thread_logs = {{10, {{1, "f10.txt"}}}, {2, {{1, "f2.txt"}}}, {1, {{1, "f1.txt"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, {}, run_res);
    }

    std::string content = read_file(tmp.path);
    size_t pos_1 = content.find("[Worker 1]");
    size_t pos_2 = content.find("[Worker 2]");
    size_t pos_10 = content.find("[Worker 10]");

    REQUIRE(pos_1 != std::string::npos);
    REQUIRE(pos_2 != std::string::npos);
    REQUIRE(pos_10 != std::string::npos);
    REQUIRE(pos_1 < pos_2);
    REQUIRE(pos_2 < pos_10);
}

TEST_CASE("write_data_to_log_file: sorts same-count entries by file path")
{
    TempFile tmp("test_log_thread_sorted_entries.txt");

    SearchRunResult run_res;
    run_res.thread_logs = {{0, {{2, "z.txt"}, {2, "a.txt"}, {5, "top.txt"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, {}, run_res);
    }

    std::string content = read_file(tmp.path);
    size_t pos_top = content.find("5 matches in: top.txt");
    size_t pos_a = content.find("2 matches in: a.txt");
    size_t pos_z = content.find("2 matches in: z.txt");

    REQUIRE(pos_top != std::string::npos);
    REQUIRE(pos_a != std::string::npos);
    REQUIRE(pos_z != std::string::npos);
    REQUIRE(pos_top < pos_a);
    REQUIRE(pos_a < pos_z);
}

TEST_CASE("write_data_to_log_file: combination of scan errors, file read errors, and logs")
{
    TempFile tmp("test_log_combined.txt");

    ErrorLogEntryList scan_errors = {{-3, "iteration failure"}};

    SearchRunResult run_res;
    run_res.file_read_errors = {{-7, "cannot open file"}};
    run_res.thread_logs = {{0, {{10, "file1.txt"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, run_res);
    }

    std::string content = read_file(tmp.path);

    REQUIRE(content.find("[SCAN ERRORS]") != std::string::npos);
    REQUIRE(content.find("(-3) iteration failure") != std::string::npos);

    REQUIRE(content.find("[FILE READ ERRORS]") != std::string::npos);
    REQUIRE(content.find("(-7) cannot open file") != std::string::npos);

    REQUIRE(content.find("[THREAD LOGS]") != std::string::npos);
    REQUIRE(content.find("[Worker 0]") != std::string::npos);
    REQUIRE(content.find("10 matches in: file1.txt") != std::string::npos);
}
