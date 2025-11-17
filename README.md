
# General info

This project is an attempt to write simplfied version of Linux 'grep -r' command in C++.

Grep, short for “global regular expression print”, is a command used for searching and matching text patterns in files contained in the regular expressions and comes pre-installed in every Linux distribution. Using '-r' flag results searching in current directory and all other subdirectories (recursively). 

## Technologies
* Ubuntu 22.04.3 LTS on Windows 10 x86_64 
* C++20
* g++ 11.4.0
* cxxopts.hpp
* Bash

## Getting started

You don't need to install any libraries :)

Just go to ./grep-r and run 'make'

Run 'make clean' if you want to remove compiled files, and than 'make' to compile again 

Now you can run ./main


### Mandatory positional parametr
string to search

### Additional parameters

```

Generic_options_desc options:
  -v [ --version ]                      prints program version
  -h [ --help ]                         produce help message