#include "../include/read_parameters.hpp"

// https://gitlab.com/yelling_mimik/cpp-grep-r-task.git

int main(int argc, char* argv[])
{
    std::string input_data, directory_name, log_file_name, result_file_name;
    unsigned int threads_num;

    if (read_cmdline_parametrs(argc, argv, input_data, directory_name, log_file_name, result_file_name, threads_num))
    {
        return 0;
    }
    

    return 0;
}