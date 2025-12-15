# cpp-grep — Multi-threaded Recursive Search Tool (C++20)

**cpp-grep** is a fast, multi-threaded, recursive file search utility inspired by `grep -r`, written in modern **C++20**.

The tool performs recursive directory traversal, filters files based on configurable rules, processes files concurrently using a thread pool, and produces deterministic, structured output.

This project is designed as a **systems-level C++ showcase**, demonstrating practical engineering trade-offs rather than a minimal demo.

---

## Key Technologies & Concepts

This project demonstrates practical use of:

- `std::filesystem` for recursive directory traversal and error-aware I/O
- `std::thread`, `std::atomic`, and explicit work distribution
- Thread-safe result aggregation
- RAII and exception-safe resource management
- Command-line parsing with **cxxopts**
- Deterministic output formatting
- Unit and integration testing with **Catch2**

---

## Features

- Recursive directory scanning with robust error handling
- Multi-threaded file processing with configurable concurrency
- Literal substring search (encoding-agnostic / Unicode-friendly)
- Deterministic result ordering
- Configurable result and log output files
- Filtering by forbidden file extensions
- Automatic skipping of oversized files
- Detailed error reporting (permissions, unreadable files, I/O failures)

---

## CI & Quality Gates

This project uses **GitLab CI** with multiple quality gates enabled:

- Build & unit tests
- **Clang-Tidy** static analysis (non-blocking)
- **AddressSanitizer + UndefinedBehaviorSanitizer**
- **ThreadSanitizer** (manual, non-blocking)
- **Code coverage**, filtered strictly to project sources (`src/`, `include/`)

The CI pipeline is intentionally strict on correctness while keeping developer ergonomics reasonable.

---

## Command-line Usage
cpp-grep [OPTIONS]

### Required
- `<pattern>` — substring to search for
- `-d, --dir <path>` — root directory to scan

### Optional
- `-t, --threads <n>` — number of worker threads (default: 4)
- `-r, --result-file <file>` — output file for matches
- `-l, --log-file <file>` — detailed diagnostic log
- `-h, --help` — show help message

### Example

cpp-grep hello -d ./project
cpp-grep TODO -d src -t 8
cpp-grep main -d . -r out.txt -l scan.log

---

## Output Format

### Result File

Sorted by number of matches (descending):

In file: src/main.cpp
Line 42: TODO: refactor worker logic
Line 81: TODO: rewrite help handler
shell
Copy code

### Log File

[SCAN ERRORS]
(-4) Failed to stat: build/temp.o : Permission denied

[FILE READ ERRORS]
(-7) Cannot open file: /etc/shadow

[THREAD LOGS]
[Thread 1230981231]
3 matches in: src/main.cpp
1 matches in: include/search_files.hpp

yaml
Copy code

---

## Build & Test

### Build (CMake)

cmake -S . -B build
cmake --build build

shell
Copy code

### Run Tests

cd build
ctest --output-on-failure

yaml
Copy code

### Requirements

- C++20-compatible compiler (GCC 11+, Clang 13+, MSVC 2022+)
- POSIX threads (Linux/macOS)

---

## Project Structure

src/ # core implementation
include/ # public headers
tests/ # unit and integration tests
README.md
CMakeLists.txt

yaml
Copy code

---

## Testing

The project includes extensive unit and integration tests covering:

- Command-line parsing
- Directory traversal
- File processing
- Multi-threaded execution
- Result and log formatting
- Error handling (permissions, unreadable files, oversized files, special files)

---

## License

MIT