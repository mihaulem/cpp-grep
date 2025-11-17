#include "types.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <thread>
#include <mutex>
#include <atomic>

namespace fs = std::filesystem;

template <typename Vec>
bool compare_vectors(const Vec& a, const Vec& b)
{
    return a.second.size() > b.second.size();
}

bool has_forbidden_extension(const fs::path&);

void get_all_files_paths(std::vector<fs::path>&, const std::string&);
      
const FileMatches process_file(const std::string&, const std::string& );

void worker_atomic( std::atomic_size_t&,
                    const std::vector<fs::path>&,
                    const std::string&,
                    SearchResults&,
                    std::mutex&,
                    AllThreadLogs&,
                    std::mutex&,
                    std::atomic_uint&,
                    std::atomic_uint&);

void process_files_with_thread_pool(const std::vector<fs::path>&,
                                    std::atomic_uint&,
                                    std::atomic_uint&,
                                    SearchResults&,
                                    AllThreadLogs&,
                                    const std::string&,
                                    const size_t);

void delete_old_output_files(const std::string&, const std::string&);
 