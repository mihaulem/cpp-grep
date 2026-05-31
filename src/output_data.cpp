#include "../include/output_data.hpp"

#include <algorithm>
#include <chrono>

static bool compare_results(const FileSearchResult& left, const FileSearchResult& right)
{
    if (left.second.size() != right.second.size()) { return left.second.size() > right.second.size(); }
    return left.first < right.first;
}

static bool compare_thread_logs(const WorkerLogEntry& left, const WorkerLogEntry& right)
{
    return left.first < right.first;
}

static bool compare_log_entries(const FileLogEntry& left, const FileLogEntry& right)
{
    if (left.match_count != right.match_count) { return left.match_count > right.match_count; }
    return left.file_path < right.file_path;
}

void write_data_to_result_file(std::ofstream& out, const SearchResults& results)
{
    if (results.empty())
    {
        out << "No matches found.\n";
        return;
    }

    std::vector<std::pair<std::string, FileMatches>> sorted(results);
    std::ranges::sort(sorted, compare_results);

    for (const auto& [filename, matches] : sorted)
    {
        out << "In file: " << filename << "\n";
        for (const auto& [line_num, text] : matches)
        {
            out << "  Line " << line_num << ": " << text << "\n";
        }

        out << "--------------------------------\n";
    }
}

void write_data_to_log_file(std::ofstream& out, const ErrorLogEntryList& scan_errors,
                            const SearchRunResult& run_results)
{
    if (!scan_errors.empty())
    {
        out << "[SCAN ERRORS]\n";
        for (const auto& err : scan_errors)
        {
            out << "  (" << err.code << ") " << err.message << "\n";
        }
        out << "\n";
    }

    if (!run_results.file_read_errors.empty())
    {
        out << "[FILE READ ERRORS]\n";
        for (const auto& err : run_results.file_read_errors)
        {
            out << "  (" << err.code << ") " << err.message << "\n";
        }
        out << "\n";
    }

    AllThreadLogs sorted_thread_logs = run_results.thread_logs;
    std::ranges::sort(sorted_thread_logs, compare_thread_logs);

    out << "[THREAD LOGS]\n";
    for (const auto& [worker_id, logs] : sorted_thread_logs)
    {
        ThreadLogEntryList sorted_logs = logs;
        std::ranges::sort(sorted_logs, compare_log_entries);

        out << "[Worker " << worker_id << "]\n";
        for (const auto& [match_count, file_path] : sorted_logs)
        {
            out << "  " << match_count << " matches in: " << file_path << "\n";
        }

        out << "\n";
    }
}

auto get_elapsed_time(const TimePoint& timer_start, const TimePoint& timer_end) -> long long
{
    return (std::chrono::duration_cast<Milliseconds>(timer_end - timer_start)).count();
}

void print_output_to_cmd(const ProgramSummary& summary)
{
    std::cout << "Searched files:     " << summary.searched_files << "\n";
    std::cout << "Files with pattern: " << summary.matched_files << "\n";
    std::cout << "Patterns count:     " << summary.matched_patterns << "\n";
    std::cout << "Result file:        " << summary.result_file << "\n";
    std::cout << "Log file:           " << summary.log_file << "\n";
    std::cout << "Used threads:       " << summary.used_threads << "\n";
    std::cout << "Elapsed time:       " << summary.elapsed_ms << " ms"<< "\n";
    std::cout << "Scan time:          " << summary.scan_ms << " ms"<< "\n";
    std::cout << "Search time:        " << summary.search_ms << " ms"<< "\n";
    std::cout << "Result write time:  " << summary.result_write_ms << " ms"<< "\n";
    std::cout << "Log write time:     " << summary.log_write_ms << " ms"<< "\n";
}
