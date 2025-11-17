#include "../include/read_parameters.hpp"


// namespace po = boost::program_options;
namespace fs = std::filesystem;                   

// A helper function to simplify the main part.
template<class T>
std::ostream& operator<<(std::ostream& os, const std::vector<T>& v)
{
    copy(v.begin(), v.end(), std::ostream_iterator<T>(os, " ")); 
    return os;
}

static void print_help_and_exit(const cxxopts::Options& opts)
{
    std::cout << opts.help() << "\n";
    exit(0);
}

static void error_and_exit(const std::string& msg, const cxxopts::Options& opts)
{
    std::cerr << "Error: " << msg << "\n\n";
    std::cout << opts.help() << "\n";
    exit(1);
}

bool read_cmdline_parametrs(int argc,
                            char* argv[],
                            std::string& pattern,
                            std::string& directory,
                            std::string& log_file,
                            std::string& result_file,
                            size_t& threads)
{
    try
    {
        cxxopts::Options options("cpp-grep", "Fast multi-threaded file search");

        options.add_options()
            ("pattern", "Pattern to search for",
                cxxopts::value<std::string>())

            ("d,dir", "Directory to search in",
                cxxopts::value<std::string>()->default_value(fs::current_path().string()))

            ("l,log-file", "Name of log file",
                cxxopts::value<std::string>()->default_value("grep.log"))

            ("r,result-file", "Name of result file",
                cxxopts::value<std::string>()->default_value("grep.txt"))

            ("t,threads", "Number of threads",
                cxxopts::value<size_t>()->default_value("4"))

            ("h,help", "Show help");

        // tell to cxxopts that "pattern" is a positional argument
        options.parse_positional({"pattern"});

        auto result = options.parse(argc, argv);

        if (result.count("help")) {print_help_and_exit(options);}

        if (!result.count("pattern")) {error_and_exit("Pattern not provided", options);}

        // write values to OUT parameters
        pattern     = result["pattern"].as<std::string>();
        directory   = result["dir"].as<std::string>();
        log_file    = result["log-file"].as<std::string>();
        result_file = result["result-file"].as<std::string>();
        threads     = result["threads"].as<size_t>();


        return false;  // SUCCESS
    }
    catch (const std::exception& e)
    {
        std::cerr << "Exception while parsing options: " << e.what() << "\n";
        return true;
    }
}