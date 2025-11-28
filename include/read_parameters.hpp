#include "cxxopts.hpp"
#include <filesystem>
#include <iostream>
#include <cstddef>

bool read_cmdline_parameters( int argc,
                             char* argv[],
                             std::string& pattern,
                             std::string& directory,
                             std::string& log_file,
                             std::string& result_file,
                             size_t& threads);
