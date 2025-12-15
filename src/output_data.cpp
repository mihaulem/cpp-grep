#include "../include/output_data.hpp"

#include <algorithm>
#include <chrono>

void write_data_to_result_file(std::ofstream& out, const SearchResults& results)
{
    if (results.empty())
    {
        out << "No matches found.\n";
        return;
    }

    std::vector<std::pair<std::string, FileMatches>> sorted(results);
    std::sort(sorted.begin(), sorted.end(), [](auto& el1, auto& el2) { return el1.second.size() > el2.second.size(); });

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

    out << "[THREAD LOGS]\n";
    for (const auto& [thread_id, logs] : run_results.thread_logs)
    {
        out << "[Thread " << thread_id << "]\n";
        for (const auto& [match_count, file_path] : logs)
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
    std::cout << "Elapsed time:       " << summary.elapsed_ms << " milliseconds"
              << "\n";
}