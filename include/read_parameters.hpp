// #include <boost/program_options.hpp>
#include "cxxopts.hpp"
#include <filesystem>
#include <iostream>
#include <fstream>
#include <algorithm>    // std::copy
#include <iterator>
#include <vector>       
#include <cstddef>

// A helper function to simplify the main part.
template<class T>
std::ostream& operator<<(std::ostream&, const std::vector<T>&);

std::string get_program_name(const std::string &);

std::string get_directory_name(const std::string &);

// bool read_cmdline_parametrs(const int &, 
//                             const char* const [], 
//                             std::string &, 
//                             std::string &, 
//                             std::string &, 
//                             std::string &, 
//                             size_t &);

bool read_cmdline_parametrs( int argc,
                             char* argv[],
                             std::string& pattern,
                             std::string& directory,
                             std::string& log_file,
                             std::string& result_file,
                             size_t& threads);
