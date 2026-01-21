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

static bool is_directory_accessible(const fs::path& dir, ErrorLogEntryList& denied, std::error_code& error_code)
{
    error_code.clear();
    fs::file_status file_status = fs::status(dir, error_code);

    if (error_code)
    {
        denied.emplace_back(scan_err::directory_permission_failure,
                            "Failed to stat: " + dir.string() + " : " + error_code.message());
        return false;
    }

    if (!fs::is_directory(file_status)) { return false; }

    auto perms = file_status.permissions();
    bool can_enter = (perms & fs::perms::owner_exec) != fs::perms::none ||
                     (perms & fs::perms::group_exec) != fs::perms::none ||
                     (perms & fs::perms::others_exec) != fs::perms::none;

    if (!can_enter)
    {
        denied.emplace_back(scan_err::directory_permission_failure, "Permission denied (enter): " + dir.string());
    }

    return can_enter;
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

static void handle_directory_child(const fs::path& child, FsScanResult& out, std::error_code& error_code)
{
    if (!is_directory_accessible(child, out.scan_errors, error_code)) { return; }

    scan_dir(child, out, error_code);

    if (error_code)
    {
        out.scan_errors.emplace_back(scan_err::iteration_failure,
                                     "Error iterating directory: " + child.string() + " : " + error_code.message());
        error_code.clear();
    }
}

void scan_dir(const fs::path& dir, FsScanResult& out, std::error_code& error_code)
{
    if (!is_directory_accessible(dir, out.scan_errors, error_code)) { return; }

    for (auto it = fs::directory_iterator(dir, error_code); !error_code && it != fs::directory_iterator(); it.increment(error_code))
    {
        const fs::path path = it->path();

        std::error_code status_error_code;
        fs::file_status file_status = fs::status(path, status_error_code);

        if (status_error_code)
        {
            out.scan_errors.emplace_back(scan_err::file_status_failure,
                                         "Failed to stat entry: " + path.string() + " : " + status_error_code.message());
            continue;
        }

        if (fs::is_directory(file_status)) { handle_directory_child(path, out, error_code); }
        else { handle_file_entry(path, out); }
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
    std::error_code error_code;

    // 1. check accessibility
    fs::file_status file_status = fs::status(file_path, error_code);
    if (error_code)
    {
        return {.total_matches = 0,
                .matched_lines = std::nullopt, 
                .error = ErrorLogEntry{scan_err::file_status_failure,
                                            "Failed to stat: " + file_path.string() + " : " + error_code.message()}};
    }

    // 2. permission check
    fs::perms perm = file_status.permissions();
    const bool can_read = (perm & fs::perms::owner_read) != fs::perms::none ||
                          (perm & fs::perms::group_read) != fs::perms::none ||
                          (perm & fs::perms::others_read) != fs::perms::none;

    if (!can_read)
    {
        return {.total_matches = 0,
                .matched_lines = std::nullopt,
                .error = ErrorLogEntry{scan_err::file_read_permission_failure, "Permission denied: " + file_path.string()}};
    }

    // 3. try to open file
    std::ifstream file(file_path);
    if (!file.is_open())
    {
        return {.total_matches = 0, 
                .matched_lines = std::nullopt, 
                .error=ErrorLogEntry{scan_err::file_open_failure, "Cannot open file: " + file_path.string()}};
    }

    // normal read
    int line_number{1};
    std::string line;
    ProcessFileResult result;
    std::size_t total_matches = 0;
    FileMatches matched_pattern_lines;
    const std::size_t pat_len = pattern.size();


    while (std::getline(file, line))
    {
        // empty pattern matches every line once
        if (pattern.empty()) 
        {
            matched_pattern_lines.emplace_back(line_number, line);
            total_matches += 1;
            line_number++;
            continue;
        }

        std::size_t pos = line.find(pattern);
        if (pos == std::string::npos)
        {
            line_number++;
            continue;
        }

        matched_pattern_lines.emplace_back(line_number, line);

        while (pos != std::string::npos) 
        {
            total_matches++;
            pos = line.find(pattern, pos + pat_len); // non-overlapping
        }

        line_number++;
    }

    return {.total_matches = total_matches, .matched_lines = std::move(matched_pattern_lines), .error=std::nullopt};
}

static void worker_atomic(std::atomic_size_t& index, const FilePaths& files, const std::string& pattern,
                          SearchRunResult& run_results, std::mutex& results_mutex, std::mutex& logs_mutex,
                          std::atomic_size_t& matched_files, std::atomic_size_t& patterns_count,
                          const size_t total_threads)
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
        size_t file_index = index.fetch_add(1, std::memory_order_relaxed);
        if (file_index >= total_files_count) { break; }

        ProcessFileResult result = process_file(files[file_index], pattern);
        if (result.error)
        {
            // add error, do not add results, do not increment counters
            local_errors.push_back(std::move(result.error.value()));
            continue;
        }

        FileMatches& matches = result.matched_lines.value();
        const std::string file_name = files[file_index].string();
        const size_t match_count = result.total_matches;

        if (match_count > 0)
        {
            patterns_count.fetch_add(match_count, std::memory_order_relaxed);
            matched_files.fetch_add(1, std::memory_order_relaxed);
            local_results.emplace_back(file_name, std::move(matches));
        }
        local_logs.emplace_back(match_count, file_name);
    }

    std::sort(local_logs.begin(), local_logs.end(),
              [](const auto& log_a, const auto& log_b) { return log_a.match_count > log_b.match_count; });

    // writing local results to shared results
    {
        std::scoped_lock lock(results_mutex);
        run_results.results.insert(run_results.results.end(), std::make_move_iterator(local_results.begin()),
                                   std::make_move_iterator(local_results.end()));
    }

    std::string thread_id_hash = std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id()));
    // writing local logs and errors to shared logs
    {
        std::scoped_lock lock(logs_mutex);
        run_results.thread_logs.emplace_back(std::move(thread_id_hash), std::move(local_logs));
        run_results.file_read_errors.insert(run_results.file_read_errors.end(),
                                            std::make_move_iterator(local_errors.begin()),
                                            std::make_move_iterator(local_errors.end()));
    }
}

void process_files_with_thread_pool(const FilePaths& files_paths, SearchRunResult& run_results,
                                    const std::string& pattern, const size_t threads_count)
{
    std::atomic_size_t index{0};
    std::atomic_size_t matched_files_count{0};
    std::atomic_size_t matched_patterns_count{0};
    std::mutex results_mutex;
    std::mutex logs_mutex;

    // launch threads
    {
        std::vector<std::jthread> threads;
        threads.reserve(threads_count);

        for (size_t i = 0; i < threads_count; i++)
        {
            threads.emplace_back(worker_atomic, std::ref(index), std::cref(files_paths), std::cref(pattern),
                                std::ref(run_results), std::ref(results_mutex), std::ref(logs_mutex),
                                std::ref(matched_files_count), std::ref(matched_patterns_count), threads_count);
        }        
    }

    run_results.matched_files = matched_files_count.load();
    run_results.matched_patterns = matched_patterns_count.load();
}