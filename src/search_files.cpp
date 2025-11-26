#include "../include/search_files.hpp"

static bool has_forbidden_extension(const fs::path& path)
{
    static const std::vector<std::string> blocked = {".o", ".obj", ".exe", ".dll"};
    auto ext = path.extension().string();
    return std::find(blocked.begin(), blocked.end(), ext) != blocked.end();
}

FilePaths collect_file_paths(const fs::path& root_dir)
{
    FilePaths file_paths;
    ErrorLogEntryList denied_entries;
    std::error_code ec;
    scan_dir(root_dir, file_paths, denied_entries, ec);

    if (ec) 
    {
        denied_entries.emplace_back(
            scan_err::status_failure,
            "Failed to scan root directory: " + root_dir.string() + " : " + ec.message());
    }

    
    return file_paths;
}

static bool is_directory_accessible(const fs::path& dir, ErrorLogEntryList& denied, std::error_code& ec)
{
    ec.clear();
    fs::file_status st = fs::status(dir, ec);

    if (ec) 
    {
        denied.emplace_back(
            scan_err::status_failure,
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
            scan_err::directory_permission,
            "Permission denied (enter): " + dir.string());
        return false;
    }

    return true;
}


static void handle_file_entry(const fs::path& p, ErrorLogEntryList& denied, FilePaths& out)
{
    std::error_code ec;
    fs::file_status st = fs::status(p, ec);

    if (ec) 
    {
        denied.emplace_back(
            scan_err::status_failure,
            "Failed to stat entry: " + p.string() + " : " + ec.message());
        return;
    }

    if (!fs::is_regular_file(st)) {return;}

    if (has_forbidden_extension(p)) {return;}

    std::error_code size_ec;
    auto size = fs::file_size(p, size_ec);

    if (size_ec) 
    {
        denied.emplace_back(
            scan_err::file_permission,
            "Failed to get size: " + p.string() + " : " + size_ec.message());
        return;
    }

    if (size > MAX_FILE_SIZE) {return;}

    out.push_back(p);
}

static void handle_directory_child( const fs::path& child, 
                                    FilePaths& out, 
                                    ErrorLogEntryList& denied, 
                                    std::error_code& ec)
{
    if (!is_directory_accessible(child, denied, ec)) {return;}

    scan_dir(child, out, denied, ec);

    if (ec) 
    {
        denied.emplace_back(
            scan_err::iteration_failure,
            "Error iterating directory: " + child.string() + " : " + ec.message());
        ec.clear();
    }
}

void scan_dir(  const fs::path& dir,
                FilePaths& out,
                ErrorLogEntryList& denied,
                std::error_code& ec)
{
    if (!is_directory_accessible(dir, denied, ec)) {return;}

    for (auto it = fs::directory_iterator(dir, ec);
         !ec && it != fs::directory_iterator();
         it.increment(ec))
    {
        const fs::path p = it->path();

        std::error_code st_ec;
        fs::file_status st = fs::status(p, st_ec);

        if (st_ec) 
        {
            denied.emplace_back(
                scan_err::status_failure,
                "Failed to stat entry: " + p.string() + " : " + st_ec.message());
            continue;
        }

        if (fs::is_directory(st)) 
            {handle_directory_child(p, out, denied, ec);} 
        else 
            {handle_file_entry(p, denied, out);}
    }

    if (ec) 
    {
        denied.emplace_back(
            scan_err::iteration_failure,
            "Error reading directory: " + dir.string() + " : " + ec.message());
        ec.clear();
    }
}


const std::optional<FileMatches> process_file(const std::filesystem::path& file_path, const std::string& pattern)
{
    std::error_code ec;

    // 1. check accessibility
    fs::file_status stat = fs::status(file_path, ec);
    if (ec) {return std::nullopt;}

    fs::perms perm = stat.permissions();
    const bool can_read =
        (perm & fs::perms::owner_read) != fs::perms::none ||
        (perm & fs::perms::group_read) != fs::perms::none ||
        (perm & fs::perms::others_read) != fs::perms::none;

    if (!can_read) {return std::nullopt;}

    // 2. try to open file
    std::ifstream file(file_path, std::ifstream::in);

    if (!file.is_open()) {return std::nullopt;}

    int line_number{1};
    std::string line;
    FileMatches matched_pattern_lines;

    while (std::getline(file, line)) 
    {
        if (line.find(pattern) != std::string::npos) 
            {matched_pattern_lines.emplace_back(line_number, line);}
        line_number++;
    }

    return matched_pattern_lines;
}

static void worker_atomic( std::atomic_size_t& index,
                    const FilePaths& files,
                    const std::string& pattern,
                    SearchResults& results,
                    std::mutex& results_mutex,
                    AllThreadLogs& logs,
                    std::mutex& logs_mutex,
                    std::atomic_uint& matched_files,
                    std::atomic_uint& patterns_count)
{
    const size_t total_files_count = files.size();
    const std::string thread_id_hash = std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id()));
    ThreadLogEntryList local_logs;
    SearchResults local_results;

    while (true) 
    {
        size_t i = index.fetch_add(1, std::memory_order_relaxed);
        if (i >= total_files_count) {break;}

        std::optional<FileMatches> matches_opt = process_file(files[i], pattern);
        const std::string file_name = files[i].string();

        if (!matches_opt) 
        {
            // File couldn't be opened
            local_logs.emplace_back(scan_err::file_permission, "Permission denied: " + file_name);
            // do not add results, do not increment counters
            continue; 
        }

        FileMatches& matches = *matches_opt;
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
                [](const auto& a, const auto& b) {return a.first > b.first;});

    // writing local results to shared results
    {
        std::scoped_lock lock(results_mutex);
        results.insert( results.end(), 
        std::make_move_iterator(local_results.begin()), 
        std::make_move_iterator(local_results.end()));
    }
                
    // writing local logs to shared logs
    {
        std::scoped_lock lock(logs_mutex);
        logs.emplace_back(thread_id_hash, std::move(local_logs));
    }
}

void process_files_with_thread_pool(const FilePaths& files_paths,
                                    std::atomic_uint& matched_files_count,
                                    std::atomic_uint& matched_patterns_count,
                                    SearchResults& results,
                                    AllThreadLogs& logs,
                                    const std::string& pattern,
                                    const size_t threads_count)
{
    std::mutex results_mutex, logs_mutex;

    std::vector<std::thread> threads;
    threads.reserve(threads_count);

    std::atomic_size_t index{0};

    for (size_t i = 0; i < threads_count; i++)
    {
        threads.emplace_back(   worker_atomic,
                                std::ref(index),
                                std::cref(files_paths),
                                std::cref(pattern),
                                std::ref(results),
                                std::ref(results_mutex),
                                std::ref(logs),
                                std::ref(logs_mutex),
                                std::ref(matched_files_count),
                                std::ref(matched_patterns_count));
    }

    for (auto& t : threads) {t.join();}
}