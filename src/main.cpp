#include "../include/read_parameters.hpp"
#include "../include/search_files.hpp"
#include "../include/output_data.hpp"

// https://gitlab.com/yelling_mimik/cpp-grep-r-task.git

int main(int argc, char *argv[])
{
//Init parameters
    std::string input_data, directory_name, log_file_name, result_file_name;
    size_t threads_count;

    if (read_cmdline_parametrs( argc, 
                                argv, 
                                input_data, 
                                directory_name, 
                                log_file_name, 
                                result_file_name, 
                                threads_count))
    {return EXIT_FAILURE;}

    const std::string pattern = input_data; 

//Start processing files
    const auto timer_start = std::chrono::high_resolution_clock::now();

    delete_old_output_files(log_file_name, result_file_name);

    std::vector<fs::path> file_paths; 
    get_all_files_paths(file_paths, directory_name);
    int searched_files_count = file_paths.size();

    std::atomic_uint matched_files_count{0};
    std::atomic_uint matched_patterns_count{0};
    std::vector<std::pair<std::string, std::vector<std::pair<int, std::string>>>> results;
    std::vector<std::pair<std::string, std::vector<std::pair<int, std::string>>>> logs;

    process_files_with_thread_pool( file_paths, 
                                    matched_files_count, 
                                    matched_patterns_count, 
                                    results, 
                                    logs, 
                                    pattern, 
                                    threads_count);

                                    
//Output results
    write_program_data(result_file_name, results,
        [](std::ofstream& f, auto& vec) { write_data_to_result_file(f, vec); });

    write_program_data(log_file_name, logs,
        [](std::ofstream& f, auto& vec) { write_data_to_log_file(f, vec); });

    const auto program_duration = get_elapsed_time(timer_start, std::chrono::high_resolution_clock::now());

    print_output_to_cmd(searched_files_count, 
                        matched_files_count, 
                        matched_patterns_count,
                        result_file_name, 
                        log_file_name, 
                        threads_count, 
                        program_duration);

    return EXIT_SUCCESS;
}