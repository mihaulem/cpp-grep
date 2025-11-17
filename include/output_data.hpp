#include "types.hpp"
#include <atomic>
#include <chrono>
#include <iostream>
#include <fstream>
#include <algorithm>

namespace fs = std::filesystem;

void print_output_to_cmd(   const int&,
                            const std::atomic_uint&,
                            const std::atomic_uint&,
                            const std::string&,
                            const std::string&, 
                            const size_t&, 
                            const int&);


void write_data_to_result_file(std::ofstream&, SearchResults&);

void write_data_to_log_file(std::ofstream&, AllThreadLogs&);

template<typename KeyType, typename ValueType, typename WriteFunc>
void write_program_data(const std::string& file_name, 
                        std::vector<std::pair<KeyType, std::vector<ValueType>>>& data,
                        WriteFunc writing_func)
{
    std::ofstream file(file_name);
    if (!file) 
    {
        std::cerr << "Error: could not open file: " << file_name << "\n";
        return;
    }

    writing_func(file, data);
}

int get_elapsed_time(   const std::chrono::_V2::system_clock::time_point, 
                        const std::chrono::_V2::system_clock::time_point);
