#include "../include/search_files.hpp"

static bool has_forbidden_extension(const fs::path& file)
{
    static const std::vector<std::string> blocked = {".o", ".a", ".so", ".obj", ".exe", ".dll", ".bin", ".tmp"};
    auto ext = file.extension().string();
    return std::find(blocked.begin(), blocked.end(), ext) != blocked.end();
}

FsScanResult collect_file_paths(const fs::path& root_dir)
{
    FsScanResult scan_result;
    std::error_code ec;
    scan_dir(root_dir, scan_result, ec);

    if (ec) 
    {
        scan_result.scan_errors.emplace_back(
            scan_err::file_status_failure,
            "Failed to scan root directory: " + root_dir.string() + " : " + ec.message());
    }

    
    return scan_result;
}

static bool is_directory_accessible(const fs::path& dir, ErrorLogEntryList& denied, std::error_code& ec)
{
    ec.clear();
    fs::file_status st = fs::status(dir, ec);

    if (ec) 
    {
        denied.emplace_back(
            scan_err::directory_permission_failure,
            "Failed to stat: " + dir.string() + " : " + ec.message());
        return false;
    }

    if (!fs::is_directory(st)) {return false;}

    auto perms = st.permissions();
    bool can_enter =
        (perms & fs::perms::owner_exec) != fs::perms::none ||
        (perms & fs::perms::group_exec) != fs::perms::none ||
        (perms & fs::perms::others_exec) != fs::perms::none;

    if (!can_enter) 
    {
        denied.emplace_back(
            scan_err::directory_permission_failure,
            "Permission denied (enter): " + dir.string());
        return false;
    }

    return true;
}

static void handle_file_entry(const fs::path& p, FsScanResult& out)
{
    std::error_code ec;
    fs::file_status st = fs::status(p, ec);

    if (ec) 
    {
        out.scan_errors.emplace_back(
            scan_err::file_status_failure,
            "Failed to stat entry: " + p.string() + " : " + ec.message());
        return;
    }

    if (!fs::is_regular_file(st)) {return;}

    if (has_forbidden_extension(p)) {return;}

    std::error_code size_ec;
    auto size = fs::file_size(p, size_ec);

    if (size_ec) 
    {
        out.scan_errors.emplace_back(
            scan_err::file_size_failure,
            "Failed to get size: " + p.string() + " : " + size_ec.message());
        return;
    }

    if (size > MAX_FILE_SIZE) {return;}

    out.files.push_back(p);
}

static void handle_directory_child( const fs::path& child, FsScanResult& out, std::error_code& ec)
{
    if (!is_directory_accessible(child, out.scan_errors, ec)) {return;}

    scan_dir(child, out, ec);

    if (ec) 
    {
        out.scan_errors.emplace_back(
            scan_err::iteration_failure,
            "Error iterating directory: " + child.string() + " : " + ec.message());
        ec.clear();
    }
}

void scan_dir(  const fs::path& dir, FsScanResult& out, std::error_code& ec)
{
    if (!is_directory_accessible(dir, out.scan_errors, ec)) {return;}

    for (auto it = fs::directory_iterator(dir, ec);
         !ec && it != fs::directory_iterator();
         it.increment(ec))
    {
        const fs::path p = it->path();

        std::error_code status_ec;
        fs::file_status st = fs::status(p, status_ec);

        if (status_ec) 
        {
            out.scan_errors.emplace_back(
                scan_err::file_status_failure,
                "Failed to stat entry: " + p.string() + " : " + status_ec.message());
            continue;
        }

        if (fs::is_directory(st)) 
            {handle_directory_child(p, out, ec);} 
        else 
            {handle_file_entry(p, out);}
    }

    if (ec) 
    {
        out.scan_errors.emplace_back(
            scan_err::iteration_failure,
            "Error reading directory: " + dir.string() + " : " + ec.message());
        ec.clear();
    }
}

const ProcessFileResult process_file(const std::filesystem::path& file_path, const std::string& pattern)
{
    std::error_code ec;

    // 1. check accessibility
    fs::file_status stat = fs::status(file_path, ec);
    if (ec) 
    {
        return { std::nullopt,
                 ErrorLogEntry{scan_err::file_status_failure,
                               "Failed to stat: " + file_path.string() } };
    }

    // 2. permission check
    fs::perms perm = stat.permissions();
    const bool can_read =
        (perm & fs::perms::owner_read) != fs::perms::none ||
        (perm & fs::perms::group_read) != fs::perms::none ||
        (perm & fs::perms::others_read) != fs::perms::none;

    if (!can_read) 
    {
        return { std::nullopt,
                 ErrorLogEntry{scan_err::file_read_permission_failure,
                               "Permission denied: " + file_path.string() } };
    }

    // 3. try to open file
    std::ifstream file(file_path);
    if (!file.is_open()) 
    {
        return { std::nullopt,
                 ErrorLogEntry{scan_err::file_open_failure,
                               "Cannot open file: " + file_path.string() } };
    }

    // normal read
    int line_number{1};
    std::string line;
    ProcessFileResult result;
    FileMatches matched_pattern_lines;

    while (std::getline(file, line)) 
    {
        if (line.find(pattern) != std::string::npos) 
            {matched_pattern_lines.emplace_back(line_number, line);}
        line_number++;
    }

    return { std::move(matched_pattern_lines), std::nullopt };
}

static void worker_atomic(  std::atomic_size_t& index,
                            const FilePaths& files,
                            const std::string& pattern,
                            SearchRunResult & run_results,
                            std::mutex& results_mutex,
                            std::mutex& logs_mutex,
                            std::atomic_size_t& matched_files,
                            std::atomic_size_t& patterns_count)
{
    const size_t total_files_count = files.size();
    const std::string thread_id_hash = std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id()));
    ThreadLogEntryList local_logs;
    ErrorLogEntryList local_errors;
    SearchResults local_results;

    while (true) 
    {
        size_t i = index.fetch_add(1, std::memory_order_relaxed);
        if (i >= total_files_count) {break;}

        ProcessFileResult result = process_file(files[i], pattern);
        if (result.error) 
        {
            // add error, do not add results, do not increment counters
            local_errors.push_back(std::move(result.error.value()));
            continue; 
        }
        
        FileMatches& matches = result.matches.value();
        const std::string file_name = files[i].string();
        const size_t match_count = matches.size();

        if (match_count > 0) 
        {
            patterns_count.fetch_add(match_count, std::memory_order_relaxed);
            matched_files.fetch_add(1, std::memory_order_relaxed);
            local_results.emplace_back(file_name, std::move(matches));
        }
        local_logs.emplace_back(match_count, file_name);
    } 

    std::sort(  local_logs.begin(), 
                local_logs.end(), 
                [](const auto& a, const auto& b) {return a.match_count > b.match_count;});

    // writing local results to shared results
    {
        std::scoped_lock lock(results_mutex);
        run_results.results.insert( run_results.results.end(), 
                                    std::make_move_iterator(local_results.begin()), 
                                    std::make_move_iterator(local_results.end()));
    }
                
    // writing local logs and errors to shared logs
    {
        std::scoped_lock lock(logs_mutex);
        run_results.thread_logs.emplace_back(thread_id_hash, std::move(local_logs));
        run_results.file_read_errors.insert( run_results.file_read_errors.end(),
                                        std::make_move_iterator(local_errors.begin()),
                                        std::make_move_iterator(local_errors.end()));
    }
}

void process_files_with_thread_pool(const FilePaths& files_paths,
                                    SearchRunResult& run_results,
                                    const std::string& pattern,
                                    const size_t threads_count)
{
    std::mutex results_mutex, logs_mutex;
    std::vector<std::thread> threads;
    threads.reserve(threads_count);
    std::atomic_size_t index{0}, matched_files_count{0}, matched_patterns_count{0};

    for (size_t i = 0; i < threads_count; i++)
    {
        threads.emplace_back(   worker_atomic,
                                std::ref(index),
                                std::cref(files_paths),
                                std::cref(pattern),
                                std::ref(run_results),
                                std::ref(results_mutex),
                                std::ref(logs_mutex),
                                std::ref(matched_files_count),
                                std::ref(matched_patterns_count));
    }

    for (auto& t : threads) {t.join();}
    run_results.matched_files = matched_files_count.load();
    run_results.matched_patterns = matched_patterns_count.load();
}