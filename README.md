# cpp-grep — Multi-threaded Recursive Search Tool (C++20)

**cpp-grep** is a fast, multi-threaded, recursive file search utility inspired by `grep -r`, written in modern **C++20**.  
It supports directory traversal, file filtering, multi-threaded processing, structured logging, and deterministic output formatting.

This project demonstrates practical use of:
- `std::filesystem` (recursive directory traversal)
- `std::thread`, `std::atomic`, and per-thread work distribution
- Exception-safe resource management and RAII
- CLI parsing with **cxxopts**
- Full unit test coverage with **Catch2**

---

## Features

- Recursive directory scanning with permission/error handling
- Multi-threaded file processing and automatic work balancing
- Literal substring search (Unicode-friendly)
- Configurable output: result file + log file
- Error reporting: permission issues, unreadable files, I/O failures
- Deterministic sorting of search results
- Forbidden-extension filtering
- Automatic skipping of oversized files

---

## Command-line usage

```
cpp-grep [OPTIONS]
```

**Required:**
- `<string>` — substring to search for
- `-d <path>` — root directory to begin scanning

**Optional:**
- `-t, --threads <n>` — number of worker threads (default: 4)
- `-r, --result-file <file>` — output results file
- `-l, --log-file <file>` — detailed log file
- `-h, --help` — show help

### Examples

```
cpp-grep hello --dir ./project
cpp-grep TODO -d src -t 8
cpp-grep --pattern main -d . -r out.txt -l scan.log
```

---

## Output format

### Result file
Sorted by number of matches (descending):

```
In file: src/main.cpp
  Line 42: TODO: refactor worker logic
  Line 81: TODO: rewrite help handler
--------------------------------
```

### Log file

```
[SCAN ERRORS]
  (-4) Failed to stat: build/temp.o : Permission denied

[FILE READ ERRORS]
  (-7) Cannot open file: /etc/shadow

[THREAD LOGS]
[Thread 1230981231]
  3 matches in: src/main.cpp
  1 matches in: include/search_files.hpp
```

---

## Build & Test

### With Make:

```
make
make tests
./tests
```

### Requirements
- C++20-compatible compiler (GCC 11+, Clang 13+, MSVC 2022+)
- pthreads (Linux/macOS)

---

## Project Structure

```
src/
 include/
 tests/
 Makefile
 README.md
```

---

## Testing

The project includes **full unit test coverage** using Catch2:

- CLI parsing  
- Directory scanning  
- File processing  
- Multi-threaded execution  
- Log/result formatting  
- Error reporting (permissions, unreadable files, symlinks, FIFOs, oversized files)

---

## License
MIT

