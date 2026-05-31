#ifndef TYPES_HPP
#define TYPES_HPP

#pragma once
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <thread>

struct CmdParams
{
    std::string pattern;
    std::string root_dir;
    std::string result_file;
    std::string log_file;
    size_t threads_count = std::max(1u, std::thread::hardware_concurrency());
    bool help_requested = false;
    bool result_output_enabled = true;
    bool log_output_enabled = true;
};

struct ProgramSummary
{
    size_t searched_files;
    size_t matched_files;
    size_t matched_patterns;
    long long elapsed_ms;
    long long scan_ms;
    long long search_ms;
    long long result_write_ms;
    long long log_write_ms;
    size_t used_threads;
    std::string result_file;
    std::string log_file;
};

struct ErrorLogEntry
{
    int code{};
    std::string message;

    ErrorLogEntry() = default;
    ErrorLogEntry(int code, std::string msg): code(code), message(std::move(msg)) {}
};

struct FileLogEntry
{
    int match_count{};
    std::string file_path;

    FileLogEntry() = default;
    FileLogEntry(int count, std::string path): match_count(count), file_path(std::move(path)){}
};

using FilePaths = std::vector<std::filesystem::path>;

using ErrorLogEntryList = std::vector<ErrorLogEntry>;
using ThreadLogEntryList = std::vector<FileLogEntry>;
using WorkerLogEntry = std::pair<size_t, ThreadLogEntryList>;
using AllThreadLogs = std::vector<WorkerLogEntry>;

using Match = std::pair<int, std::string>;
using FileMatches = std::vector<Match>;
using FileSearchResult = std::pair<std::string, FileMatches>;
using SearchResults = std::vector<FileSearchResult>;

using Clock = std::chrono::system_clock;
using TimePoint = Clock::time_point;
using Milliseconds = std::chrono::milliseconds;

struct FsScanResult
{
    FilePaths files;
    ErrorLogEntryList scan_errors;
};

struct ProcessFileResult
{
    std::size_t total_matches{0};
    FileMatches matched_lines;
    std::optional<ErrorLogEntry> error;
};

struct SearchRunResult
{
    SearchResults results;
    AllThreadLogs thread_logs;
    ErrorLogEntryList file_read_errors;
    size_t matched_files{0};
    size_t matched_patterns{0};
    size_t used_threads{0};
};

namespace scan_err
{
    static constexpr int cli_invalid_argument = -100; // invalid command line argument

    static constexpr int directory_permission_failure = -1; // cannot enter directory
    static constexpr int iteration_failure = -3;            // directory_iterator failure
    static constexpr int file_size_failure = -5;            // cannot get file size
    static constexpr int file_status_failure = -4;          // stat() on file failed during scan
    static constexpr int file_open_failure = -7;            // cannot open file during process_file
    static constexpr int file_too_big = -8;                 // file exceeds maximum allowed size
} // namespace scan_err

#endif // TYPES_HPP
