#include <boost/thread.hpp>
#include <boost/filesystem.hpp>
#include <boost/lexical_cast.hpp>
#include <iostream>
#include <queue>
#include <vector>
#include <map>
#include <algorithm>
#include <chrono>
// g++ -Wall -O3 -lboost_thread -lboost_program_options -lboost_filesystem

extern boost::mutex global_mutex;
extern uint matched_files_number;
extern uint matched_patterns_number;

namespace fs = boost::filesystem;

template <typename Vec>
bool compare_vectors(const Vec& a, const Vec& b)
{
    return a.second.size() > b.second.size();
}

void process_file(  const fs::path&, 
                    std::map<const std::string, std::vector<uint>>&,
                     const std::string&);
      
void worker_thread( std::queue<fs::path>&, 
                    boost::mutex&, 
                    std::map<const std::string, std::vector<uint>>&,
                    std::map<const std::string, std::vector<std::string>>&, 
                    const std::string&);

void process_files_with_thread_pool(const std::vector<fs::path>&, 
                                    std::map<const std::string, std::vector<uint>>&, 
                                    std::map<const std::string, std::vector<std::string>>&, 
                                    const std::string&, 
                                    const uint&);

void delete_old_output_files(const std::string&, const std::string&);

void get_all_files_pathes(std::vector<fs::path>&, std::string);

std::string get_line_by_number(const std::string&, const int&);

void print_output_to_cmd(   const uint&, 
                            const std::string&,
                            const std::string&, 
                            const uint&, 
                            const uint&);


template<typename KeyType, typename ValueType>
void write_data_to_result_file(std::ofstream& file, std::vector<std::pair<KeyType, std::vector<ValueType>>>& sorted_results_map)
{
    for (const auto& pair : sorted_results_map) 
    {
        for (const auto& i : pair.second) 
        {
            file << pair.first << " : " <<  i << " : "  << get_line_by_number(pair.first, i) << "\n";
        }
        file << "\n";
    }
}

template<typename KeyType, typename ValueType>
void write_data_to_log_file(std::ofstream& file, std::vector<std::pair<KeyType, std::vector<ValueType>>>& sorted_logs_map)
{
    for (const auto& pair : sorted_logs_map) 
    {
        file << pair.first << " : ";
        for (const auto& i : pair.second) 
        {
            file << i << "; ";
        }
        file << "\n";
    }
}

template<typename KeyType, typename ValueType>
void write_program_data(std::string &file_name, 
                        std::map<const KeyType, std::vector<ValueType>>& output_map, 
                        void (*writing_func)(std::ofstream&, std::vector<std::pair<KeyType, std::vector<ValueType>>>&))
{
    // Sort the map by vector size
    std::vector<std::pair<KeyType, std::vector<ValueType>>> sorted_vector_of_pairs(output_map.begin(), output_map.end());
    std::sort(sorted_vector_of_pairs.begin(), sorted_vector_of_pairs.end(), compare_vectors<std::pair<KeyType, std::vector<ValueType>>>);

    std::ofstream file(file_name);
    if (!file.is_open()) 
    {
        std::cerr << "Error: could not open file." << "\n";
    }

    writing_func(file, sorted_vector_of_pairs);
    file.close();
}

uint get_elapsed_time(  const std::chrono::_V2::system_clock::time_point, 
                        const std::chrono::_V2::system_clock::time_point);
