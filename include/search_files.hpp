#include "types.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <thread>
#include <mutex>
#include <atomic>

namespace fs = std::filesystem;

constexpr size_t MAX_FILE_SIZE = 50 * 1024 * 1024; // 50 MB

template <typename Vec>
bool compare_vectors(const Vec& a, const Vec& b)
{
    return a.second.size() > b.second.size();
}

void get_all_files_paths(std::vector<fs::path>&, const std::string&);

void process_files_with_thread_pool(const std::vector<fs::path>&,
                                    std::atomic_uint&,
                                    std::atomic_uint&,
                                    SearchResults&,
                                    AllThreadLogs&,
                                    const std::string&,
                                    const size_t);

void delete_old_output_files(const std::string&, const std::string&);