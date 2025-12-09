#include "types.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

template <typename WriterFunc> void write_file(const std::string& filename, WriterFunc writer)
{
    std::ofstream out(filename);
    if (!out.is_open())
    {
        std::cerr << "Error: could not open file: " << filename << "\n";
        return;
    }
    writer(out);
}

void write_data_to_result_file(std::ofstream& /*out*/, const SearchResults& /*results*/);

void write_data_to_log_file(std::ofstream& /*out*/, const ErrorLogEntryList& /*scan_errors*/,
                            const SearchRunResult& /*run_results*/);

auto get_elapsed_time(const TimePoint& /*timer_start*/, const TimePoint& /*timer_end*/) -> long long;

void print_output_to_cmd(const ProgramSummary& /*summary*/);
