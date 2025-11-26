#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <utility>

// Type definitions for matches and logs
using FilePaths             = std::vector<std::filesystem::path>;
using ErrorLogEntry         = std::pair<int, std::string>;
using ErrorLogEntryList           = std::vector<ErrorLogEntry>;

using Match                 = std::pair<int, std::string>;
using FileMatches           = std::vector<Match>;
using FileSearchResult      = std::pair<std::string, FileMatches>;
using SearchResults         = std::vector<FileSearchResult>;

using FileLogEntry          = std::pair<int, std::string>;
using ThreadLogEntryList    = std::vector<FileLogEntry>;
using ThreadLogRecord       = std::pair<std::string, ThreadLogEntryList>;
using AllThreadLogs         = std::vector<ThreadLogRecord>;

namespace scan_err 
{
    static constexpr int directory_permission = -1;
    static constexpr int file_permission      = -2;
    static constexpr int status_failure       = -3;
    static constexpr int iteration_failure    = -4;
}