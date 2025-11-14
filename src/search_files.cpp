#include "../include/search_files.hpp"

bool has_forbidden_extension(const fs::path& path)
{
    static const std::vector<std::string> blocked = {".o", ".obj", ".exe", ".dll"};
    auto ext = path.extension().string();
    return std::find(blocked.begin(), blocked.end(), ext) != blocked.end();
}

void get_all_files_paths(std::vector<fs::path>& file_paths, const std::string& root_dir)
{
    try 
    {
        for (const auto& entry : fs::recursive_directory_iterator(root_dir, fs::directory_options::skip_permission_denied))
        {
            const auto p = entry.path();

            if (fs::is_regular_file(p) && !has_forbidden_extension(p))
            {
                file_paths.push_back(p);
            }
        }
    }
    catch (const fs::filesystem_error& e) 
    {
        std::cerr << "Error scanning '" << root_dir
                  << "': " << e.code().message() << "\n";
    }
}

const std::vector<std::pair<int, std::string>> process_file(const std::string& file_path_str, const std::string& pattern)
{
    std::ifstream file(file_path_str, std::ifstream::in);
    int line_number{1};
    std::string line;
    std::vector<std::pair<int, std::string>> matched_pattern_lines;

    if (!file.is_open()) 
    {
        std::cerr << "Error: could not open file " << file_path_str << "\n";
        return matched_pattern_lines;
    }

    while (std::getline(file, line)) 
    {
        if (line.find(pattern) != std::string::npos) 
        {
            matched_pattern_lines.emplace_back(line_number, line);
        }
        line_number++;
    }

    return matched_pattern_lines;
}

void worker_atomic( std::atomic_size_t& index,
                    const std::vector<fs::path>& files,
                    const std::string& pattern,
                    std::vector<std::pair<std::string, std::vector<std::pair<int, std::string>>>>& results,
                    std::mutex& results_mutex,
                    std::vector<std::pair<std::string, std::vector<std::pair<int, std::string>>>>& logs,
                    std::mutex& logs_mutex,
                    std::atomic_uint& matched_files,
                    std::atomic_uint& patterns_count)
{
    const size_t total_files_count = files.size();
    const std::string thread_id_hash = std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id()));
    std::vector<std::pair<int, std::string>> local_logs;
    std::vector<std::pair<std::string, std::vector<std::pair<int, std::string>>>> local_results;

    while (true) 
    {
        size_t i = index.fetch_add(1, std::memory_order_relaxed);
        if (i >= total_files_count) {break;}

        const std::string file_name = files[i].string();
        std::vector<std::pair<int, std::string>> matches = process_file(file_name, pattern);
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

    // writing local logs and results to shared logs and results
    {
        std::scoped_lock lock(logs_mutex);
        results.insert( results.end(), 
                        std::make_move_iterator(local_results.begin()), 
                        std::make_move_iterator(local_results.end()));
        logs.emplace_back(thread_id_hash, std::move(local_logs));
    }
}

void process_files_with_thread_pool(const std::vector<fs::path>& files_paths,
                                    std::atomic_uint& matched_files_count,
                                    std::atomic_uint& matched_patterns_count,
                                    std::vector<std::pair<std::string, std::vector<std::pair<int, std::string>>>>& results_map,
                                    std::vector<std::pair<std::string, std::vector<std::pair<int, std::string>>>>& logs_map,
                                    const std::string& pattern,
                                    const size_t threads_count)
{
    // Create a mutex to protect the task queue
    std::mutex results_mutex, logs_mutex;

    std::vector<std::thread> threads;
    threads.reserve(threads_count);

    std::atomic_size_t index{0};
    // std::atomic_uint searched_files{0};

    for (size_t i = 0; i < threads_count; i++)
    {
        threads.emplace_back(   worker_atomic,
                                std::ref(index),
                                std::cref(files_paths),
                                std::cref(pattern),
                                std::ref(results_map),
                                std::ref(results_mutex),
                                std::ref(logs_map),
                                std::ref(logs_mutex),
                                std::ref(matched_files_count),
                                std::ref(matched_patterns_count));
    }

    for (auto& t : threads) {t.join();}
}

void delete_old_output_files(const std::string& result_file_name, const std::string& log_file_name)
{
    fs::path result_file_path(result_file_name);
    fs::path log_file_path(log_file_name);
    if (fs::exists(result_file_path)) {fs::remove(result_file_path);}
    if (fs::exists(log_file_path)) {fs::remove(log_file_path);}
}
