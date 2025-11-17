#pragma once
#include <string>
#include <vector>
#include <utility>

// Type definitions for matches and logs

using Match          = std::pair<int, std::string>;
using FileMatches       = std::vector<Match>;
using FileSearchResult    = std::pair<std::string, FileMatches>;
using SearchResults     = std::vector<FileSearchResult>;

using FileLogEntry          = std::pair<int, std::string>;
using ThreadLogEntryList    = std::vector<FileLogEntry>;
using ThreadLogRecord       = std::pair<std::string, ThreadLogEntryList>;
using AllThreadLogs         = std::vector<ThreadLogRecord>;