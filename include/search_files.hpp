#include "types.hpp"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;

constexpr size_t MAX_FILE_SIZE = 50 * 1024 * 1024; // 50 MB

template <typename Vec>
bool compare_vectors(const Vec& a, const Vec& b)
{
    return a.second.size() > b.second.size();
}

FsScanResult collect_file_paths(const fs::path&);

void scan_dir(const fs::path&, FsScanResult&, std::error_code&);

const ProcessFileResult process_file(const std::filesystem::path&, const std::string&);

void process_files_with_thread_pool(const FilePaths&,
                                    SearchRunResult&,
                                    const std::string&,
                                    const size_t);

void delete_old_output_files(const std::string&, const std::string&);