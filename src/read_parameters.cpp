#include "../include/read_parameters.hpp"

#include <cstddef>
#include <cxxopts.hpp>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

void print_help()
{
    std::cout <<
        R"(Usage: cpp-grep [OPTIONS]

    Multi-threaded recursive grep-like search tool (C++20).

    Options:
    positional, --pattern <string>       Pattern to search for (required).
    -d,         --dir <path>             Root directory to scan (default: current directory).
    -t,         --threads <n>            Number of worker threads (default: 4).
    -r,         --result-file <file>     Path to output results file (default: grep.txt).
    -l,         --log-file <file>        Path to log file with scan/report info (default: grep.log).
                --no-output              Do not write result/log files; useful for benchmarks.
                --no-result              Do not write result file.
                --no-log                 Do not write log file.
    -h,         --help                   Print this help message and exit.

    Examples:
    cpp-grep hello --dir ./project
    cpp-grep TODO -d src --threads 8
    cpp-grep --pattern main -d . -r out.txt -l scan.log

    Notes:
    - Hidden files and directories are included.
    - Files larger than MAX_FILE_SIZE are skipped.
    - Forbidden extensions: .o, .a, .so, .obj, .exe, .dll, .bin, .tmp
    - Search is literal (not regex).
    )";
}

bool read_cmdline_parameters(int argc, char* argv[], CmdParams& params, ErrorLogEntryList& errors)
{
    cxxopts::Options options("cpp-grep", "Fast multi-threaded file search");

    options.add_options()("pattern", "Pattern to search for", cxxopts::value<std::string>())(
        "d,dir", "Directory to search in", cxxopts::value<std::string>()->default_value(fs::current_path().string()))(
        "l,log-file", "Log file name", cxxopts::value<std::string>()->default_value("grep.log"))(
        "r,result-file", "Result file name", cxxopts::value<std::string>()->default_value("grep.txt"))(
        "t,threads", "Threads count", cxxopts::value<size_t>()->default_value("4"))("no-output",
                                                                                    "Do not write result/log files")(
        "no-result", "Do not write result file")("no-log", "Do not write log file")("h,help", "Show help");

    options.parse_positional({"pattern"});

    cxxopts::ParseResult result;
    try
    {
        result = options.parse(argc, argv);
    }
    catch (const std::exception& e)
    {
        errors.emplace_back(scan_err::cli_invalid_argument, std::string("CLI parse error: ") + e.what());
        return false;
    }

    if (result.contains("help"))
    {
        params.help_requested = true;
        return true;
    }

    if (!result.contains("pattern"))
    {
        errors.emplace_back(scan_err::cli_invalid_argument, "Pattern not provided.");
        return false;
    }

    // extract values
    params.pattern = result["pattern"].as<std::string>();
    params.root_dir = result["dir"].as<std::string>();
    params.log_file = result["log-file"].as<std::string>();
    params.result_file = result["result-file"].as<std::string>();
    params.threads_count = result["threads"].as<size_t>();
    params.result_output_enabled = !result.contains("no-output") && !result.contains("no-result");
    params.log_output_enabled = !result.contains("no-output") && !result.contains("no-log");

    if (params.pattern.empty())
    {
        errors.emplace_back(scan_err::cli_invalid_argument, "Pattern cannot be empty.");
        return false;
    }

    std::error_code status_error;
    fs::file_status root_status = fs::status(params.root_dir, status_error);
    if (status_error || !fs::exists(root_status))
    {
        errors.emplace_back(scan_err::cli_invalid_argument, "Directory does not exist: " + params.root_dir);
        return false;
    }

    if (!fs::is_directory(root_status))
    {
        errors.emplace_back(scan_err::cli_invalid_argument, "Path is not a directory: " + params.root_dir);
        return false;
    }

    if (params.threads_count == 0)
    {
        errors.emplace_back(scan_err::cli_invalid_argument, "Threads count must be >= 1.");
        return false;
    }

    return true;
}
