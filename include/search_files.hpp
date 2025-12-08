#include "types.hpp"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <mutex>
#include <thread>
#include <atomic>

namespace fs = std::filesystem;

constexpr size_t MAX_FILE_SIZE = 50 * 1024 * 1024; // 50 MB

template <typename Vec>
auto compare_vectors(const Vec& a, const Vec& b) -> bool
{
    return a.second.size() > b.second.size();
}

auto collect_file_paths(const fs::path&) -> FsScanResult;

void scan_dir(const fs::path&, FsScanResult&, std::error_code&);

auto process_file(const std::filesystem::path&, const std::string&) -> ProcessFileResult;

void process_files_with_thread_pool(const FilePaths&,
                                    SearchRunResult&,
                                    const std::string&,
                                    size_t);

void delete_old_output_files(const std::string&, const std::string&);