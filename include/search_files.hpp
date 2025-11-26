#include "types.hpp"
#include <iostream>
#include <fstream>
#include <optional>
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

FilePaths collect_file_paths(const fs::path&);

void scan_dir(const fs::path&, FilePaths&, ErrorLogEntryList&, std::error_code&);

const std::optional<FileMatches> process_file(const std::filesystem::path&, const std::string&);

void process_files_with_thread_pool(const FilePaths&,
                                    std::atomic_uint&,
                                    std::atomic_uint&,
                                    SearchResults&,
                                    AllThreadLogs&,
                                    const std::string&,
                                    const size_t);

void delete_old_output_files(const std::string&, const std::string&);