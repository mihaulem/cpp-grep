#include "../include/read_parameters.hpp"

namespace po = boost::program_options;

// A helper function to simplify the main part.
template<class T>
std::ostream& operator<<(std::ostream& os, const std::vector<T>& v)
{
    copy(v.begin(), v.end(), std::ostream_iterator<T>(os, " ")); 
    return os;
}

std::string get_program_name(const std::string &program_full_name)
{
    return program_full_name.substr(program_full_name.find_last_of("/") + 1);
}

std::string get_directory_name(const std::string &program_full_name)
{
    return program_full_name.substr(0, program_full_name.find_last_of("/") + 1);
}

int read_cmdline_parametrs(const int &argc, const char* const argv[], std::string &input_data, std::string &directory_name,
                                         std::string &log_file_name, std::string &result_file_name, unsigned int &threads_num)
{
    const std::string program_version = "1.0.0";

    const std::string program_full_name = argv[0];
    
    const std::string program_name = get_program_name(program_full_name);
    const std::string log_file_ext = ".log";
    const std::string result_file_ext = ".txt";

    const unsigned int default_threads_num = 4;
    const std::string default_directory_name = get_directory_name(program_full_name); 
    const std::string default_log_file_name = program_name + log_file_ext; 
    const std::string default_result_file_name = program_name + result_file_ext; 
    const std::string default_config_file_to_use = default_directory_name + "../config_files/multiple_sources.conf";

    std::string config_file_to_use;
    po::positional_options_description pos_options_desc;
    po::options_description cmdline_options, config_file_options, 
    visible_options("Mandatory positional option: \n\t\t\t\t\tdata to search\n\nAdditional allowed options");

    try
    {
        // Declare a group of options that will be allowed only on command line
        po::options_description generic_options_desc("Generic_options_desc options");
        generic_options_desc.add_options()
            ("version,v", "print version string")
            ("help", "produce help message")    
            ("config,c", po::value<std::string>(&config_file_to_use)->default_value(default_config_file_to_use),
                    "name of a configuration file")
            ;
            
        // Declare a group of options that will be allowed both on command line and in config file
        po::options_description config_options_desc("Configuration");
        config_options_desc.add_options()
            ("dir,d", po::value<std::string>(&directory_name)->default_value(default_directory_name),
                "start directory where program needs to look for files (also in subfolders)")
            ("log_file,l", po::value<std::string>(&log_file_name)->default_value(default_log_file_name), 
                "name of log file ")
            ("result_file,r", po::value<std::string>(&result_file_name)->default_value(default_result_file_name), 
                "name of result file")
            ("threads,t", po::value<unsigned int>(&threads_num)->default_value(default_threads_num), 
                "number of threads in the pool")
            ;

        // Hidden options, will be allowed both on command line and in config file, but will not be shown to the user.
        po::options_description hidden_options_desc("Hidden options");
        hidden_options_desc.add_options()
            ("input_data", po::value<std::string>(&input_data), "string to search")
            ;

        cmdline_options.add(generic_options_desc).add(config_options_desc).add(hidden_options_desc);
        config_file_options.add(config_options_desc).add(hidden_options_desc);
        visible_options.add(generic_options_desc).add(config_options_desc);
            
        const char* version_temp_str = "version"; 
        const char* help_temp_str = "help"; 
        const char* input_data_temp_str = "input_data"; 
        const char* dir_temp_str = "dir"; 
        const char* log_file_temp_str = "log_file"; 
        const char* result_file_temp_str = "result_file"; 
        const char* threads_temp_str = "threads"; 

        pos_options_desc.add(input_data_temp_str, -1);

        po::variables_map vm;
        po::store(po::command_line_parser(argc, argv).options(cmdline_options).positional(pos_options_desc).run(), vm);
        po::notify(vm);

        if (vm.count(help_temp_str))
        {
            std::cout << visible_options << "\n";
            return 1;
        }

        if (vm.count(version_temp_str))
        {
            std::cout << "Version:\t" << program_version << "\n";
            return 1;
        }

        std::ifstream ifs(config_file_to_use.c_str());
        if (!ifs)
        {
            std::cout << "Config file:\tnot found\n";
            if (!vm.count(input_data_temp_str))
            {
                std::cout << "Input data not passed in cmd-line nor found in config file" << "\n";
                return 1;
            }
        }
        else
        {
            std::cout << "Config file:\t" << config_file_to_use << "\n";
            po::store(parse_config_file(ifs, config_file_options), vm);
            po::notify(vm);
        }

        if (vm.count(input_data_temp_str))
            std::cout << "Input data:\t" << vm[input_data_temp_str].as<std::string>() << "\n";
        if (vm.count(dir_temp_str))
            std::cout << "Directory:\t" << vm[dir_temp_str].as<std::string>() << "\n";
        if (vm.count(log_file_temp_str))
            std::cout << "Log file:\t" << vm[log_file_temp_str].as<std::string>() << "\n";
        if (vm.count(result_file_temp_str))
            std::cout << "Result file:\t" << vm[result_file_temp_str].as<std::string>() << "\n";
        if (vm.count(threads_temp_str))
            std::cout << "Threads:\t" << vm[threads_temp_str].as<unsigned int>() << "\n";
        
        return 0;
    }
    catch (const po::error &ex)
    {
        std::cerr << ex.what() << "\n";
        std::cout << "\n" << visible_options << "\n";
        return 1;
    }
}
