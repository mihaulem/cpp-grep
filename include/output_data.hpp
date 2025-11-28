#include "types.hpp"
#include <chrono>
#include <iostream>
#include <fstream>
#include <algorithm>

namespace fs = std::filesystem;

template<typename WriterFunc>
void write_file(const std::string& filename, WriterFunc writer)
{
    std::ofstream out(filename);
    if (!out.is_open())
    {
        std::cerr << "Error: could not open file: " << filename << "\n";
        return;
    }
    writer(out);
}

void write_data_to_result_file(std::ofstream&, const SearchResults&);

void write_data_to_log_file(std::ofstream&, const ErrorLogEntryList&, const SearchRunResult&);

long long get_elapsed_time(const TimePoint, const TimePoint);

void print_output_to_cmd(const ProgramSummary&);
