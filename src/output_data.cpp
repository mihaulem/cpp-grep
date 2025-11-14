#include "../include/search_files.hpp"
#include "../include/output_data.hpp"

void print_output_to_cmd( const int& searched_files_count, 
                          const std::atomic_uint& matched_files_count,
                          const std::atomic_uint& matched_patterns_count,
                          const std::string& result_file_name, 
                          const std::string& log_file_name,
                          const size_t& threads_count,
                          const int& program_duration)
{
    std::cout << "Searched files:     " << searched_files_count << "\n";
    std::cout << "Files with pattern: " << matched_files_count << "\n";
    std::cout << "Patterns count:    "  << matched_patterns_count << "\n";
    std::cout << "Result file:        " << result_file_name << "\n";
    std::cout << "Log file:           " << log_file_name << "\n";
    std::cout << "Used threads:       " << threads_count << "\n";
    std::cout << "Elapsed time:       " << program_duration << " miliseconds" << "\n";
}

int get_elapsed_time(  const std::chrono::_V2::system_clock::time_point timer_start, 
                        const std::chrono::_V2::system_clock::time_point timer_end)
{
    return (std::chrono::duration_cast<std::chrono::milliseconds>(timer_end - timer_start)).count(); 
}
