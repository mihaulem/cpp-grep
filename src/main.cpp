#include "../include/read_parameters.hpp"
#include "../include/search_files.hpp"
#include "../include/output_data.hpp"

// https://gitlab.com/yelling_mimik/cpp-grep-r-task.git

int main(int argc, char *argv[])
{
//Init parameters
    std::string input_data, directory_name, log_file_name, result_file_name;
    size_t threads_count;

    if (!read_cmdline_parameters( argc, 
                                argv, 
                                input_data, 
                                directory_name, 
                                log_file_name, 
                                result_file_name, 
                                threads_count))
    {return EXIT_FAILURE;}

    const std::string pattern = input_data; 
    const fs::path root_dir(directory_name);

//Start processing files
    const auto timer_start = Clock::now();
    FsScanResult fs_scan = collect_file_paths(root_dir);
    SearchRunResult search_result;
    
    process_files_with_thread_pool( fs_scan.files, 
                                    search_result,
                                    pattern, 
                                    threads_count);
                            
//Output results
write_file(result_file_name,
    [&](auto& out){ write_data_to_result_file(out, search_result.results); });

write_file(log_file_name,
    [&](auto& out){ write_data_to_log_file(out, fs_scan.scan_errors, search_result); });

    ProgramSummary summary{
        fs_scan.files.size(),
        search_result.matched_files,
        search_result.matched_patterns,
        get_elapsed_time(timer_start, Clock::now()),
        threads_count,
        result_file_name,
        log_file_name
    };

    print_output_to_cmd(summary);

    return EXIT_SUCCESS;
}