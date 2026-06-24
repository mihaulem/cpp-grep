#include "types.hpp"

namespace fs = std::filesystem;

constexpr size_t MAX_FILE_SIZE = size_t{101} * 1024 * 1024;  // 101 MB
constexpr size_t MAX_FILES_PER_CHUNK = 64;
constexpr size_t BULK_READ_THRESHOLD = 1 * 1024 * 1024;  // 1 MB

template <typename Vec> auto compare_vectors(const Vec& vec1, const Vec& vec2) -> bool
{
    return vec1.second.size() > vec2.second.size();
}

auto collect_file_paths(const fs::path&, size_t threads_count = 1) -> FsScanResult;

void scan_dir(const fs::path&, FsScanResult&, std::error_code&);

auto process_file(const std::filesystem::path&, const std::string&) -> ProcessFileResult;

void process_files_with_thread_pool(const FilePaths&, SearchRunResult&, const std::string&, size_t);
