#include "types.hpp"
#include "cxxopts.hpp"
#include <filesystem>
#include <iostream>
#include <cstddef>

void print_help();

auto read_cmdline_parameters( int argc, char* argv[], CmdParams& params, ErrorLogEntryList& errors) -> bool;
