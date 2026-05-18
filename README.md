# cpp-grep — Multi-threaded Recursive Search Tool (C++20)

[![pipeline status](https://gitlab.com/yelling_mimic/cpp-grep/badges/main/pipeline.svg)](https://gitlab.com/yelling_mimic/cpp-grep/-/commits/main)
[![coverage report](https://gitlab.com/yelling_mimic/cpp-grep/badges/main/coverage.svg)](https://gitlab.com/yelling_mimic/cpp-grep/-/commits/main)

**cpp-grep** is a fast, multi-threaded, recursive file search utility inspired by `grep -r`, written in modern **C++20**.

The tool performs recursive directory traversal, applies configurable file filters, processes files concurrently using a thread pool, and produces deterministic, structured output.

This project is designed as a **systems-level C++ showcase**, focusing on correctness, robustness, and engineering trade-offs rather than minimalism.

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
- Multi-stage **Docker** builds for reproducible environments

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

## Docker

Build the image:
```bash
docker build -t cpp-grep .
```

Run:
```bash
docker run --rm cpp-grep --help
```

---

## CI & Quality Gates

This project uses **GitLab CI** with multiple quality gates enabled:

- Build and unit tests
- **Clang-Tidy** static analysis (non-blocking)
- **AddressSanitizer** and **UndefinedBehaviorSanitizer**
- **ThreadSanitizer** (non-blocking, documented limitations)
- **Code coverage**, filtered strictly to project sources (`src/`, `include/`)

The CI pipeline is intentionally strict on correctness while remaining developer-friendly.

---

## Command-line Usage

```bash
cpp-grep [OPTIONS]
```

### Required

- `<pattern>` — substring to search for

### Optional

- `-d, --dir <path>` — root directory to scan (default: current directory)
- `-t, --threads <n>` — number of worker threads (default: 4)
- `-r, --result-file <file>` — output file for matches (default: `grep.txt`)
- `-l, --log-file <file>` — detailed diagnostic log (default: `grep.log`)
- `-h, --help` — show help message

### Examples

```bash
cpp-grep hello -d ./project
cpp-grep TODO -d src -t 8
cpp-grep main -d . -r out.txt -l scan.log
```

---

## Output Format

### Result File

Results are sorted by number of matches (descending):

```text
In file: src/main.cpp
  Line 42: TODO: refactor worker logic
  Line 81: TODO: rewrite help handler
--------------------------------
```

### Log File

```text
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

### Build (CMake + Ninja)

```bash
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-ninja -j$(nproc)
```

### Run Tests

```bash
cd build-ninja
ctest --output-on-failure
```

### Requirements

- C++20-compatible compiler (GCC 11+, Clang 13+, MSVC 2022+)
- POSIX threads (Linux/macOS)
- Ninja (recommended; used in CI)

---

## Benchmarks

Benchmarks are scripted in `benchmark/scripts`, with data generated into
`benchmark/data` and raw results stored in `benchmark/results/raw_results.csv`.
Plots are generated into `benchmark/plots` (see `benchmark/README.md` for the
exact commands).

Metrics per scenario:
- **Time vs Threads** (median with 25–75% band; log‑Y used when variance spans >1 order)
- **Speedup vs Threads** (S(n)=T1/Tn) with ideal scaling line and Amdahl fit
- **Efficiency vs Threads** (E=S/n)

You can inspect plots without embedding them all; the combined overview is:
`benchmark/plots/speedup_all_scenarios.png`.

### Results (current dataset)

Based on `benchmark/results/raw_results.csv`:
- **Small**: ~2.0× speedup at 16 threads, efficiency ~0.13 — overhead dominates.
- **Medium**: ~6.0× speedup at 16 threads, efficiency ~0.38 — gains flatten after ~8 threads.
- **Large**: ~5.8× speedup at 16 threads, efficiency ~0.36 — best scaling among scenarios, still diminishing returns.

These results align with the plots in `benchmark/plots`.

---

## Project Structure

```text
src/            # core implementation
include/        # public headers
third_party/    # third party headers
tests/          # unit and integration tests
CMakeLists.txt
README.md
```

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
