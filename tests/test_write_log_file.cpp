#include "catch.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../include/output_data.hpp"
#include "../include/types.hpp"
#include "temp_utils.hpp"

static std::string read_file(const std::string& path)
{
    std::ifstream f(path);
    REQUIRE(f.is_open());
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

TEST_CASE("write_data_to_log_file: empty logs produces only [THREAD LOGS] section")
{
    TempFile tmp("test_log_empty.txt");

    ErrorLogEntryList scan_errors;
    SearchRunResult rr; // empty thread_logs, empty file_read_errors

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, rr);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("[SCAN ERRORS]") == std::string::npos);
    REQUIRE(t.find("[FILE READ ERRORS]") == std::string::npos);
    REQUIRE(t.find("[THREAD LOGS]") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: prints scan errors section")
{
    TempFile tmp("test_log_scan.txt");

    ErrorLogEntryList scan_errors = {{-3, "iteration failure"}, {-4, "status failure"}};

    SearchRunResult rr;

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, rr);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("[SCAN ERRORS]") != std::string::npos);
    REQUIRE(t.find("(-3) iteration failure") != std::string::npos);
    REQUIRE(t.find("(-4) status failure") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: prints file read errors section")
{
    TempFile tmp("test_log_file_read.txt");

    ErrorLogEntryList scan_errors;

    SearchRunResult rr;
    rr.file_read_errors = {{-7, "cannot open"}, {-6, "permission denied"}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, rr);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("[FILE READ ERRORS]") != std::string::npos);
    REQUIRE(t.find("(-7) cannot open") != std::string::npos);
    REQUIRE(t.find("(-6) permission denied") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: prints thread logs for single thread")
{
    TempFile tmp("test_log_thread_single.txt");

    ErrorLogEntryList scan_errors;

    SearchRunResult rr;
    rr.thread_logs = {{"0", {{5, "a.txt"}, {2, "b.txt"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, rr);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("[THREAD LOGS]") != std::string::npos);
    REQUIRE(t.find("[Thread 0]") != std::string::npos);
    REQUIRE(t.find("5 matches in: a.txt") != std::string::npos);
    REQUIRE(t.find("2 matches in: b.txt") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: prints thread logs for multiple threads")
{
    TempFile tmp("test_log_thread_multi.txt");

    ErrorLogEntryList scan_errors;

    SearchRunResult rr;
    rr.thread_logs = {{"1", {{1, "f1.txt"}}}, {"2", {{3, "f2.txt"}, {7, "f3.txt"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, rr);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("[Thread 1]") != std::string::npos);
    REQUIRE(t.find("1 matches in: f1.txt") != std::string::npos);

    REQUIRE(t.find("[Thread 2]") != std::string::npos);
    REQUIRE(t.find("3 matches in: f2.txt") != std::string::npos);
    REQUIRE(t.find("7 matches in: f3.txt") != std::string::npos);
}

TEST_CASE("write_data_to_log_file: combination of scan errors, file read errors, and logs")
{
    TempFile tmp("test_log_combined.txt");

    ErrorLogEntryList scan_errors = {{-3, "iteration failure"}};

    SearchRunResult rr;
    rr.file_read_errors = {{-7, "cannot open file"}};
    rr.thread_logs = {{"0", {{10, "file1.txt"}}}};

    {
        std::ofstream out(tmp.path);
        write_data_to_log_file(out, scan_errors, rr);
    }

    std::string t = read_file(tmp.path);

    REQUIRE(t.find("[SCAN ERRORS]") != std::string::npos);
    REQUIRE(t.find("(-3) iteration failure") != std::string::npos);

    REQUIRE(t.find("[FILE READ ERRORS]") != std::string::npos);
    REQUIRE(t.find("(-7) cannot open file") != std::string::npos);

    REQUIRE(t.find("[THREAD LOGS]") != std::string::npos);
    REQUIRE(t.find("[Thread 0]") != std::string::npos);
    REQUIRE(t.find("10 matches in: file1.txt") != std::string::npos);
}