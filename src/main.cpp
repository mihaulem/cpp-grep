#include "../include/output_data.hpp"
#include "../include/read_parameters.hpp"
#include "../include/search_files.hpp"

#include <iostream>

// https://gitlab.com/yelling_mimik/cpp-grep-r-task.git

static void print_cli_errors(const ErrorLogEntryList& errors)
{
    for (const auto& err : errors)
    {
        std::cerr << "Error (" << err.code << "): " << err.message << "\n";
    }
    std::cerr << "Use --help for usage.\n";
}

auto main(int argc, char* argv[]) -> int
{
    // Init parameters
    CmdParams params;
    ErrorLogEntryList errors;
    if (!read_cmdline_parameters(argc, argv, params, errors))
    {
        print_cli_errors(errors);
        return EXIT_FAILURE;
    }

    if (params.help_requested)
    {
        print_help();
        return EXIT_SUCCESS;
    }

    const fs::path root_dir(params.root_dir);

    // Start processing files
    const auto timer_start = Clock::now();
    const auto scan_start = Clock::now();
    FsScanResult fs_scan = collect_file_paths(root_dir, params.threads_count);
    const auto scan_end = Clock::now();
    SearchRunResult search_result;

    const auto search_start = Clock::now();
    process_files_with_thread_pool(fs_scan.files, search_result, params.pattern, params.threads_count);
    const auto search_end = Clock::now();

    long long result_write_ms = 0;
    long long log_write_ms = 0;

    if (params.result_output_enabled)
    {
        const auto result_write_start = Clock::now();
        bool result_written = write_file(params.result_file, [&](std::ofstream& out)
                                         { write_data_to_result_file(out, search_result.results); });
        result_write_ms = get_elapsed_time(result_write_start, Clock::now());
        if (!result_written) { return EXIT_FAILURE; }
    }

    if (params.log_output_enabled)
    {
        const auto log_write_start = Clock::now();
        bool log_written = write_file(params.log_file, [&](std::ofstream& out)
                                      { write_data_to_log_file(out, fs_scan.scan_errors, search_result); });
        log_write_ms = get_elapsed_time(log_write_start, Clock::now());

        if (!log_written) { return EXIT_FAILURE; }
    }

    ProgramSummary summary{.searched_files = fs_scan.files.size(),
                           .matched_files = search_result.matched_files,
                           .matched_patterns = search_result.matched_patterns,
                           .elapsed_ms = get_elapsed_time(timer_start, Clock::now()),
                           .scan_ms = get_elapsed_time(scan_start, scan_end),
                           .search_ms = get_elapsed_time(search_start, search_end),
                           .result_write_ms = result_write_ms,
                           .log_write_ms = log_write_ms,
                           .used_threads = search_result.used_threads,
                           .result_file = params.result_output_enabled ? params.result_file : "disabled",
                           .log_file = params.log_output_enabled ? params.log_file : "disabled"};

    print_output_to_cmd(summary);

    return EXIT_SUCCESS;
}
