#include "../include/search_files.hpp"

#include <algorithm>
#include <atomic>
#include <fstream>
#include <mutex>
#include <thread>

static bool has_forbidden_extension(const fs::path& file)
{
    static const std::vector<std::string> blocked = {".o", ".a", ".so", ".obj", ".exe", ".dll", ".bin", ".tmp"};
    auto ext = file.extension().string();
    return std::find(blocked.begin(), blocked.end(), ext) != blocked.end();
}

static auto resolve_worker_count(const size_t requested_threads, const size_t total_files_count) -> size_t
{
    const size_t minimum_one_worker = std::max<size_t>(1, requested_threads);
    if (total_files_count == 0) { return 0; }

    // Tiny workloads do not benefit from idle workers, but they still pay
    // thread creation and teardown overhead.
    return std::min(minimum_one_worker, total_files_count);
}

static auto clamp_chunk_size(const size_t value, const size_t upper_bound) -> size_t
{
    return std::max<size_t>(1, std::min(value, upper_bound));
}

static auto compute_base_chunk_size(const size_t total_files_count, const size_t worker_count) -> size_t
{
    if (worker_count == 0) { return 1; }
    return clamp_chunk_size(total_files_count / (worker_count * 4), MAX_FILES_PER_CHUNK);
}

static auto compute_runtime_chunk_size(const size_t start, const size_t total_files_count, const size_t worker_count,
                                       const size_t base_chunk_size) -> size_t
{
    const size_t remaining_files = total_files_count - start;
    const size_t tail_chunk_size = clamp_chunk_size(remaining_files / (worker_count * 2), base_chunk_size);
    return std::min(base_chunk_size, tail_chunk_size);
}

static auto claim_next_chunk(std::atomic_size_t& index, const size_t total_files_count, const size_t worker_count)
    -> std::pair<size_t, size_t>
{
    if (worker_count == 0 || total_files_count == 0) { return {total_files_count, total_files_count}; }

    const size_t base_chunk_size = compute_base_chunk_size(total_files_count, worker_count);
    size_t start = index.load(std::memory_order_relaxed);

    while (start < total_files_count)
    {
        const size_t chunk_size = compute_runtime_chunk_size(start, total_files_count, worker_count, base_chunk_size);
        const size_t next = std::min(start + chunk_size, total_files_count);

        if (index.compare_exchange_weak(start, next, std::memory_order_relaxed))
        {
            return {start, next};
        }
    }

    return {total_files_count, total_files_count};
}

FsScanResult collect_file_paths(const fs::path& root_dir)
{
    FsScanResult scan_result;
    std::error_code error_code;
    scan_dir(root_dir, scan_result, error_code);

    if (error_code)
    {
        scan_result.scan_errors.emplace_back(scan_err::file_status_failure,
                                             "Failed to scan root directory: " + root_dir.string() + " : " +
                                                 error_code.message());
    }

    return scan_result;
}

static void handle_file_entry(const fs::path& path, FsScanResult& out)
{
    std::error_code error_code;
    fs::file_status file_stat = fs::status(path, error_code);

    if (error_code)
    {
        out.scan_errors.emplace_back(scan_err::file_status_failure,
                                     "Failed to stat entry: " + path.string() + " : " + error_code.message());
        return;
    }

    if (!fs::is_regular_file(file_stat)) { return; }

    if (has_forbidden_extension(path)) { return; }

    std::error_code size_ec;
    auto size = fs::file_size(path, size_ec);

    if (size_ec)
    {
        out.scan_errors.emplace_back(scan_err::file_size_failure,
                                     "Failed to get size: " + path.string() + " : " + size_ec.message());
        return;
    }

    if (size > MAX_FILE_SIZE)
    {
        out.scan_errors.emplace_back(scan_err::file_too_big, "File too large: " + path.string());
        return;
    }

    out.files.push_back(path);
}

void scan_dir(const fs::path& dir, FsScanResult& out, std::error_code& error_code)
{
    error_code.clear();
    fs::file_status dir_status = fs::status(dir, error_code);
    if (error_code)
    {
        out.scan_errors.emplace_back(scan_err::directory_permission_failure,
                                     "Failed to stat directory: " + dir.string() + " : " + error_code.message());
        error_code.clear();
        return;
    }

    if (!fs::is_directory(dir_status)) { return; }

    for (auto it = fs::directory_iterator(dir, error_code); !error_code && it != fs::directory_iterator(); it.increment(error_code))
    {
        const fs::path path = it->path();

        std::error_code symlink_status_error;
        fs::file_status entry_status = fs::symlink_status(path, symlink_status_error);

        if (symlink_status_error)
        {
            out.scan_errors.emplace_back(scan_err::file_status_failure,
                                         "Failed to stat entry: " + path.string() + " : " +
                                             symlink_status_error.message());
            continue;
        }

        if (fs::is_directory(entry_status)) { scan_dir(path, out, error_code); }
        else
        {
            // Nested symlink dirs are not recursed; symlinked files are resolved by handle_file_entry.
            handle_file_entry(path, out);
        }
    }

    if (error_code)
    {
        out.scan_errors.emplace_back(scan_err::iteration_failure,
                                     "Error reading directory: " + dir.string() + " : " + error_code.message());
        error_code.clear();
    }
}

ProcessFileResult process_file(const std::filesystem::path& file_path, const std::string& pattern)
{
    // The OS open call is the source of truth for file readability at
    // processing time, especially if the file changed after discovery.
    std::ifstream file(file_path);
    if (!file.is_open())
    {
        return {.total_matches = 0,
                .matched_lines = {},
                .error = ErrorLogEntry{scan_err::file_open_failure, "Cannot open file: " + file_path.string()}};
    }

    // normal read
    int line_number{1};
    std::string line;
    std::size_t total_matches = 0;
    FileMatches matched_pattern_lines;
    const std::size_t pat_len = pattern.size();


    while (std::getline(file, line))
    {
        // empty pattern matches every line once
        if (pattern.empty())
        {
            matched_pattern_lines.emplace_back(line_number, line);
            ++total_matches;
            ++line_number;
            continue;
        }

        std::size_t pos = line.find(pattern);
        if (pos == std::string::npos)
        {
            ++line_number;
            continue;
        }

        matched_pattern_lines.emplace_back(line_number, line);

        while (pos != std::string::npos)
        {
            ++total_matches;
            pos = line.find(pattern, pos + pat_len); // non-overlapping
        }

        ++line_number;
    }

    return {.total_matches = total_matches, .matched_lines = std::move(matched_pattern_lines), .error = std::nullopt};
}

static void worker_atomic(std::atomic_size_t& index, const FilePaths& files, const std::string& pattern,
                          SearchRunResult& run_results, std::mutex& results_mutex, std::mutex& logs_mutex,
                          std::atomic_size_t& matched_files, std::atomic_size_t& patterns_count,
                          const size_t total_threads, const size_t worker_id)
{
    const size_t total_files_count = files.size();
    const size_t approx_files_per_thread = (total_files_count / total_threads) + 1;
    constexpr size_t EXPECTED_MATCH_PERCENTAGE = 10;

    SearchResults local_results;
    local_results.reserve(approx_files_per_thread / EXPECTED_MATCH_PERCENTAGE); // assuming 10% of files may match

    ThreadLogEntryList local_logs;
    local_logs.reserve(approx_files_per_thread);

    ErrorLogEntryList local_errors;

    while (true)
    {
        const auto [chunk_start, chunk_end] = claim_next_chunk(index, total_files_count, total_threads);
        if (chunk_start >= total_files_count) { break; }

        for (size_t file_index = chunk_start; file_index < chunk_end; ++file_index)
        {
            ProcessFileResult result = process_file(files[file_index], pattern);
            if (result.error)
            {
                // File-read failures still count as consumed work for the
                // scheduler, but they do not contribute to search results.
                local_errors.push_back(std::move(*result.error));
                continue;
            }

            std::string file_name = files[file_index].string();
            const size_t match_count = result.total_matches;

            if (match_count > 0)
            {
                patterns_count.fetch_add(match_count, std::memory_order_relaxed);
                matched_files.fetch_add(1, std::memory_order_relaxed);
                local_results.emplace_back(file_name, std::move(result.matched_lines));
            }
            local_logs.emplace_back(match_count, std::move(file_name));
        }
    }

    // writing local results to shared results
    {
        std::scoped_lock lock(results_mutex);
        run_results.results.insert(run_results.results.end(), std::make_move_iterator(local_results.begin()),
                                   std::make_move_iterator(local_results.end()));
    }

    // writing local logs and errors to shared logs
    {
        std::scoped_lock lock(logs_mutex);
        run_results.thread_logs.emplace_back(worker_id, std::move(local_logs));
        run_results.file_read_errors.insert(run_results.file_read_errors.end(),
                                            std::make_move_iterator(local_errors.begin()),
                                            std::make_move_iterator(local_errors.end()));
    }
}

void process_files_with_thread_pool(const FilePaths& files_paths, SearchRunResult& run_results,
                                    const std::string& pattern, const size_t threads_count)
{
    const size_t worker_count = resolve_worker_count(threads_count, files_paths.size());
    run_results.used_threads = worker_count;
    if (worker_count == 0) { return; }

    std::atomic_size_t index{0};
    std::atomic_size_t matched_files_count{0};
    std::atomic_size_t matched_patterns_count{0};
    std::mutex results_mutex;
    std::mutex logs_mutex;

    // launch threads
    {
        std::vector<std::jthread> threads;
        threads.reserve(worker_count);

        for (size_t i = 0; i < worker_count; i++)
        {
            threads.emplace_back(worker_atomic, std::ref(index), std::cref(files_paths), std::cref(pattern),
                                 std::ref(run_results), std::ref(results_mutex), std::ref(logs_mutex),
                                 std::ref(matched_files_count), std::ref(matched_patterns_count), worker_count, i);
        }
    }

    run_results.matched_files = matched_files_count.load();
    run_results.matched_patterns = matched_patterns_count.load();
}
