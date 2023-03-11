#include <boost/thread.hpp>
#include <boost/filesystem.hpp>
#include "../include/search_files.hpp"

boost::mutex global_mutex;
uint matched_files_number{0};
uint matched_patterns_number{0};

void process_file(const fs::path& file_path, 
                  std::map<const std::string, std::vector<uint>>& results_map, 
                  const std::string& pattern)
{
    const std::string file_path_str = file_path.string();
    std::ifstream file(file_path_str);
    uint line_number{1};
    std::string line;
    std::vector<uint> matched_pattern_lines_numbers;
    uint local_matched_files_number{0};
    uint local_matched_patterns_number{0};
    bool is_file_matched{false};

    if (!file.is_open()) 
    {
        std::cerr << "Error: could not open file " << file_path_str << "\n";
        return;
    }

    while (std::getline(file, line)) 
    {
        if (line.find(pattern) != std::string::npos) 
        {
            if (!is_file_matched)
            {
              local_matched_files_number++;
              is_file_matched = true;
            }
            local_matched_patterns_number++;
            matched_pattern_lines_numbers.push_back(line_number);
        }
        line_number++;
    }

    if (!matched_pattern_lines_numbers.empty())
    {
        results_map.insert(std::make_pair(file_path_str, matched_pattern_lines_numbers));
    }

    // Lock the mutex before modifying the global value
    boost::unique_lock<boost::mutex> lock(global_mutex);
    matched_files_number+=local_matched_files_number;
    matched_patterns_number+=local_matched_patterns_number;
    lock.unlock();
}

void worker_thread( std::queue<fs::path>& task_queue, 
                    boost::mutex& queue_mutex, 
                    std::map<const std::string, std::vector<uint>>& results_map,
                    std::map<const std::string, std::vector<std::string>>& logs_map, 
                    const std::string& pattern)
{
    std::vector<std::string> thread_processed_files_list;
    while (true) {
        fs::path file_path;
 
        // Lock the queue mutex and check if there is a task to do
        {
            boost::unique_lock<boost::mutex> lock(queue_mutex);
            if (!task_queue.empty()) 
            {
                // Get the next task from the queue
                file_path = task_queue.front();
                task_queue.pop();
            } 
            else 
            {
                // If there are no tasks, wait until there is one
                break;
            }
        }

        thread_processed_files_list.push_back(file_path.string());
        process_file(file_path, results_map, pattern);
    }

    std::string threadId_str = boost::lexical_cast<std::string>(boost::this_thread::get_id());
    logs_map.insert(std::make_pair(threadId_str, thread_processed_files_list));
}

void process_files_with_thread_pool(const std::vector<fs::path>& file_pathes, 
                                    std::map<const std::string, std::vector<uint>>& results_map, 
                                    std::map<const std::string, std::vector<std::string>>& logs_map, 
                                    const std::string& pattern, 
                                    const uint& num_threads)
{
    // Create a task queue with the files to process
    std::queue<fs::path> task_queue;
    for (const auto& file_path : file_pathes) 
    {
        task_queue.push(file_path);
    }

    // Create a mutex to protect the task queue
    boost::mutex queue_mutex;

    // Create a thread pool and timer_start the worker threads
    boost::thread_group thread_pool;
    for (size_t i = 0; i < num_threads; ++i) 
    {
        thread_pool.create_thread(boost::bind(worker_thread, 
                                              boost::ref(task_queue), 
                                              boost::ref(queue_mutex), 
                                              boost::ref(results_map),
                                              boost::ref(logs_map),
                                              boost::ref(pattern)));
    }

    // Wait for all the worker threads to finish
    thread_pool.join_all();
}

void delete_old_output_files(const std::string& result_file_name, const std::string& log_file_name)
{
    fs::path result_file_path(result_file_name);
    fs::path log_file_path(log_file_name);

    if (fs::exists(result_file_path)) 
        fs::remove(result_file_path);
    if (fs::exists(log_file_path))
        fs::remove(log_file_path);
}

void get_all_files_pathes(std::vector<fs::path>& file_pathes, std::string root_dir)
{
    fs::recursive_directory_iterator end_iter;
    for (fs::recursive_directory_iterator it(root_dir); it != end_iter; ++it) 
    {
        if (fs::is_regular_file(*it)) 
        {
            file_pathes.push_back(*it);
        }
    }
}


std::string get_line_by_number(const std::string& file_name, const int& line_number)
{
    std::ifstream file(file_name);

    if (file.is_open()) 
    {
        std::string line;
        int current_line{1};

        while (std::getline(file, line)) 
        {
            if (current_line++ == line_number) 
            {
                return line;
            }
        }
    }

    return "";
}

void print_output_to_cmd( const uint& searched_files_number, 
                          const std::string& result_file_name, 
                          const std::string& log_file_path,
                          const uint& threads_number,
                          const uint& program_duration)
{
    std::cout << "Searched files:     " << searched_files_number << "\n";
    std::cout << "Files with pattern: " << matched_files_number << "\n";
    std::cout << "Patterns number:    " << matched_patterns_number << "\n";
    std::cout << "Result file:        " << result_file_name << "\n";
    std::cout << "Log file:           " << log_file_path << "\n";
    std::cout << "Used threads:       " << threads_number << "\n";
    std::cout << "Elapsed time:       " << program_duration << " miliseconds" << "\n";
}

uint get_elapsed_time(const std::chrono::_V2::system_clock::time_point timer_start, const std::chrono::_V2::system_clock::time_point timer_end)
{
    return (std::chrono::duration_cast<std::chrono::milliseconds>(timer_end - timer_start)).count(); 
}
