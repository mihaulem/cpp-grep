#include "types.hpp"
#include <cstddef>
#include <cxxopts.hpp>
#include <filesystem>
#include <iostream>

void print_help();

auto read_cmdline_parameters(int argc, char* argv[], CmdParams& params, ErrorLogEntryList& errors) -> bool;
