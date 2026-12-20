#include "../include/search_files.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <string_view>
#include <thread>

static bool has_forbidden_extension(const fs::path& file)
{
    static constexpr std::array<std::string_view, 8> blocked = {".o", ".a", ".so", ".obj", ".exe", ".dll", ".bin", ".tmp"};
    const auto ext = file.extension().string();
    return std::ranges::find(blocked, ext) != blocked.end();
}

static auto resolve_worker_count(const size_t requested_threads, const size_t total_files_count) -> size_t
{
    const size_t minimum_one_worker = std::max<size_t>(1, requested_threads);
    if (total_files_count == 0) { return 0; }

    // Tiny workloads do not benefit from idle workers, but they still pay thread creation and teardown overhead.
    return std::min(minimum_one_worker, total_files_count);
}

static auto clamp_chunk_size(const size_t value, const size_t upper_bound) -> size_t
{ return std::max<size_t>(1, std::min(value, upper_bound)); }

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

        if (index.compare_exchange_weak(start, next, std::memory_order_relaxed)) { return {start, next}; }
    }

    return {total_files_count, total_files_count};
}

static void handle_file_entry(const fs::directory_entry& entry, FsScanResult& out)
{
    const fs::path& path = entry.path();
    std::error_code status_ec;
    fs::file_status file_stat = entry.status(status_ec);

    if (status_ec)
    {
        out.scan_errors.emplace_back(scan_err::file_status_failure,
                                     "Failed to stat entry: " + path.string() + " : " + status_ec.message());
        return;
    }

    if (!fs::is_regular_file(file_stat)) { return; }

    if (has_forbidden_extension(path)) { return; }

    std::error_code size_ec;
    auto size = entry.file_size(size_ec);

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

static void process_directory(const fs::path& dir, FsScanResult& out, std::vector<fs::path>& subdirs,
                              std::error_code& iter_ec)
{
    for (auto it = fs::directory_iterator(dir, iter_ec); !iter_ec && it != fs::directory_iterator();
         it.increment(iter_ec))
    {
        std::error_code sl_ec;
        fs::file_status est = it->symlink_status(sl_ec);
        if (sl_ec)
        {
            out.scan_errors.emplace_back(scan_err::file_status_failure,
                                         "Failed to stat entry: " + it->path().string() + " : " + sl_ec.message());
            continue;
        }
        if (fs::is_directory(est))
        {
            subdirs.push_back(it->path());
            continue;
        }
        handle_file_entry(*it, out);
    }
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

    std::vector<fs::path> subdirs;
    std::error_code iter_ec;
    process_directory(dir, out, subdirs, iter_ec);

    for (const auto& sub : subdirs)
    {
        scan_dir(sub, out, error_code);
    }

    if (iter_ec)
    {
        out.scan_errors.emplace_back(scan_err::iteration_failure,
                                     "Error reading directory: " + dir.string() + " : " + iter_ec.message());
    }
}

static void scan_worker(size_t thread_id, std::mutex& queue_mutex, std::condition_variable& cond_var,
                        std::deque<fs::path>& queue, size_t& pending_dirs, std::vector<FsScanResult>& thread_results)
{
    FsScanResult& local = thread_results[thread_id];
    std::vector<fs::path> subdirs;
    std::vector<fs::path> dirs;
    constexpr size_t MAX_DIRS_PER_CHUNK = 8;

    while (true)
    {
        dirs.clear();
        {
            std::unique_lock lock(queue_mutex);
            cond_var.wait(lock, [&]() -> bool { return !queue.empty() || pending_dirs == 0; });
            if (queue.empty() && pending_dirs == 0) { break; }
            size_t chunk_size = std::min(queue.size(), MAX_DIRS_PER_CHUNK);
            for (size_t i = 0; i < chunk_size; ++i)
            {
                dirs.push_back(queue.front());
                queue.pop_front();
            }
        }

        subdirs.clear();
        for (const auto& dir : dirs)
        {
            std::error_code iter_ec;
            process_directory(dir, local, subdirs, iter_ec);
            if (iter_ec)
            {
                local.scan_errors.emplace_back(scan_err::iteration_failure,
                                               "Error reading directory: " + dir.string() + " : " + iter_ec.message());
            }
        }

        {
            std::lock_guard lock(queue_mutex);
            pending_dirs -= dirs.size();
            for (const auto& dir : subdirs)
            {
                queue.push_back(dir);
            }
            pending_dirs += subdirs.size();
            cond_var.notify_all();
        }
    }
}

FsScanResult collect_file_paths(const fs::path& root_dir, size_t threads_count)
{
    FsScanResult result;
    std::error_code status_ec;
    fs::file_status dir_status = fs::status(root_dir, status_ec);
    if (status_ec)
    {
        result.scan_errors.emplace_back(scan_err::file_status_failure,
                                        "Failed to scan root directory: " + root_dir.string() + " : " +
                                            status_ec.message());
        return result;
    }
    if (!fs::is_directory(dir_status)) { return result; }
    if (threads_count <= 1)
    {
        std::error_code iter_ec;
        scan_dir(root_dir, result, iter_ec);
        return result;
    }

    std::mutex queue_mutex;
    std::condition_variable cond_var;
    std::deque<fs::path> queue;
    size_t pending_dirs = 1;
    queue.push_back(root_dir);

    std::vector<FsScanResult> thread_results(threads_count);

    {
        std::vector<std::jthread> threads;
        threads.reserve(threads_count);
        for (size_t i = 0; i < threads_count; ++i)
        {
            threads.emplace_back(scan_worker, i, std::ref(queue_mutex), std::ref(cond_var), std::ref(queue),
                                 std::ref(pending_dirs), std::ref(thread_results));
        }
    }

    for (auto& local : thread_results)
    {
        result.files.insert(result.files.end(), std::make_move_iterator(local.files.begin()),
                            std::make_move_iterator(local.files.end()));
        result.scan_errors.insert(result.scan_errors.end(), std::make_move_iterator(local.scan_errors.begin()),
                                  std::make_move_iterator(local.scan_errors.end()));
    }

    return result;
}

ProcessFileResult process_file(const std::filesystem::path& file_path, const std::string& pattern)
{
    std::ifstream file(file_path, std::ios::binary | std::ios::ate);
    if (!file.is_open())
    {
        return {.total_matches = 0,
                .matched_lines = {},
                .error = ErrorLogEntry{scan_err::file_open_failure, "Cannot open file: " + file_path.string()}};
    }

    const auto file_size = file.tellg();
    if (file_size <= 0) { return {.total_matches = 0, .matched_lines = {}, .error = std::nullopt}; }

    // PATH A: bulk-read for small files (<= threshold)
    if (static_cast<size_t>(file_size) <= BULK_READ_THRESHOLD)
    {
        file.seekg(0, std::ios::beg);
        std::string buffer(static_cast<size_t>(file_size), '\0');
        file.read(buffer.data(), file_size);
        const auto actual_size = static_cast<size_t>(file.gcount());
        buffer.resize(actual_size);

        const std::string_view buf(buffer);
        const std::string_view pat(pattern);
        const std::size_t pat_len = pat.size();
        size_t pos = 0;
        int line_number = 1;
        size_t total_matches = 0;
        FileMatches matched_lines;

        while (pos < actual_size)
        {
            const size_t newline = buf.find('\n', pos);
            const size_t line_end = (newline == std::string_view::npos) ? actual_size : newline;
            const size_t next_pos = (newline == std::string_view::npos) ? actual_size : newline + 1;
            const std::string_view line_sv = buf.substr(pos, line_end - pos);
            if (pat.empty())
            {
                matched_lines.emplace_back(line_number, std::string(line_sv));
                ++total_matches;
            }
            else
            {
                size_t match_pos = line_sv.find(pat);
                if (match_pos != std::string_view::npos)
                {
                    matched_lines.emplace_back(line_number, std::string(line_sv));
                    while (match_pos != std::string_view::npos)
                    {
                        ++total_matches;
                        match_pos = line_sv.find(pat, match_pos + pat_len);
                    }
                }
            }
            ++line_number;
            pos = next_pos;
        }
        return {.total_matches = total_matches, .matched_lines = std::move(matched_lines), .error = std::nullopt};
    }

    // PATH B: streaming getline for large files — reuse binary stream
    file.seekg(0, std::ios::beg);
    int line_number = 1;
    std::string line;
    size_t total_matches = 0;
    FileMatches matched_lines;
    const std::size_t pat_len = pattern.size();

    while (std::getline(file, line))
    {
        if (pattern.empty())
        {
            matched_lines.emplace_back(line_number, line);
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
        matched_lines.emplace_back(line_number, line);
        while (pos != std::string::npos)
        {
            ++total_matches;
            pos = line.find(pattern, pos + pat_len);
        }
        ++line_number;
    }
    return {total_matches, std::move(matched_lines), std::nullopt};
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
