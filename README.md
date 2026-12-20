# cpp-grep

[![CI](https://img.shields.io/github/actions/workflow/status/mihaulem/cpp-grep/ci.yml?branch=main&style=flat-square&label=CI)](https://github.com/mihaulem/cpp-grep/actions/workflows/ci.yml) ![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white) ![CMake](https://img.shields.io/badge/CMake-Presets-064F8C?style=flat-square&logo=cmake&logoColor=white) ![Sanitizers](https://img.shields.io/badge/Sanitizers-ASan%20%7C%20UBSan%20%7C%20TSan-2EA44F?style=flat-square) ![Linux](https://img.shields.io/badge/Platform-Linux-FCC624?style=flat-square&logo=linux&logoColor=black) [![License: MIT](https://img.shields.io/badge/License-MIT-blue?style=flat-square)](LICENSE)

Multi-threaded C++20 command-line tool for recursive literal text search across file trees on Linux. Built around predictable memory bounds, deterministic output ordering, and sanitizer-verified thread safety.

## Architecture & Concurrency

The execution pipeline separates file discovery, parallel content search, and deterministic output formatting:

1. **Parallel Directory Discovery (`collect_file_paths`)** — A pool of `std::jthread` workers traverses subdirectories concurrently using a shared work queue (`std::deque` + `std::condition_variable`) in batches of up to 8 directories. File metadata is inspected directly from cached `std::filesystem::directory_entry` states to avoid redundant `stat` syscalls. Symlinked directories, binary object extensions (`.o`, `.a`, `.so`, `.obj`, `.exe`, `.dll`, `.bin`, `.tmp`), and files over `101 MB` are filtered out during traversal.
2. **Adaptive Chunk Scheduling (`process_files_with_thread_pool`)** — Search workers claim file index ranges from a shared `std::atomic_size_t` counter (`memory_order_relaxed` compare-exchange loop) instead of locking a task queue per file. Chunk sizes start up to `64` files to reduce atomic contention and shrink automatically on the remaining tail to prevent straggler threads.
3. **Size-Dispatched Hybrid File Reader (`process_file`)** — Files up to `1 MB` use a single-allocation bulk read into a `std::string` buffer scanned line-by-line with zero-copy `std::string_view` slices, copying strings only when a line matches. Files larger than `1 MB` switch to streaming `std::getline` reads, capping peak per-thread buffer memory at `1 MB`.
4. **Lock-Minimal Aggregation & Deterministic Output** — Each worker accumulates matches, per-file counts, and I/O errors in pre-reserved thread-local vectors and merges them into shared state once at thread exit under `std::scoped_lock`. Final results are sorted by match count descending, then file path ascending.

## Benchmarks & Engineering Trade-offs

Benchmarks run against generated datasets validated by `benchmark/data/expected.json` across three workload suites (`regime_based`, `normalized`, `normalized_tree`), three output modes (`search-only`, `result-only`, `full-cli`), and thread counts `1, 2, 4, 8, 16` using a shuffled execution plan (Intel Core i5-12400F, Release build, GCC 14).

### Verified Performance Results

- **68.4 ms to 25.0 ms at 16 threads (~2.7x faster after optimizations):** End-to-end runtime on nested small-file directory trees (`normalized_tree/small_files_depth4`, 10,000 files across 4 directory levels, `search-only` mode) dropped from `68.4 ms` to `25.0 ms` after combining cached `directory_entry` metadata, parallel directory traversal, adaptive chunking, and the `1 MB` bulk-read threshold.
- **Up to 5.3x multi-threaded speedup:** Scaling from 1 thread to 16 threads reaches `5.3x` end-to-end speedup on content-heavy workloads (`regime_based/medium_files`), where file I/O and substring scanning dominate serial process startup.
- **Tested and rejected alternatives:** `mmap` on 10,000 small files ran `11.5x` slower than bulk `read()` because 4 syscalls per file (`open`, `fstat`, `mmap`, `madvise`) outweighed microsecond-scale reads. Fixed 1 MB chunked reads with `memmove` line-carry buffers underperformed in all regimes. Full data and phase breakdowns are documented in [`docs/OPTIMIZATIONS.md`](docs/OPTIMIZATIONS.md).

### Trade-offs vs System `grep` and `ripgrep`

`cpp-grep` is an engineering showcase of standard C++20 concurrency (`std::jthread`, `std::filesystem`, `std::string_view`) rather than a drop-in replacement for GNU `grep` or `ripgrep`. Production tools achieve higher raw throughput through lower-level mechanisms not used here:

- **Substring engine:** GNU `grep` and `ripgrep` use SIMD-accelerated single-byte/multi-byte prefilters (SSE2/AVX2 `memchr` variants with Two-Way or Boyer-Moore-Horspool skip tables), whereas `cpp-grep` uses standard `std::string_view::find` per line.
- **Filesystem & I/O layer:** `std::filesystem` and `std::ifstream` allocate path objects and stream state per file, whereas `ripgrep` and GNU `grep` use direct POSIX descriptors (`openat`, `getdents64`, large raw `read` buffers).
- **Deterministic global sorting:** `cpp-grep` stores all matched lines in memory to sort output globally by match count before writing files, whereas `grep` streams matches directly to `stdout` without global ordering.

To reproduce benchmarks and SVG plots locally (uses only the Python 3.10+ standard library):

```bash
cmake --workflow --preset release
python3 benchmark/scripts/generate_data.py
python3 benchmark/scripts/run_benchmarks.py
python3 benchmark/scripts/plot_results.py
```

## Build, Test & Quality Gates

Requires a C++20 compiler (GCC 14+ or Clang 18+), CMake 3.25+, and Ninja. Catch2 `v3.5.4` is fetched automatically when `BUILD_TESTING=ON`.

```bash
# Configure, build, and run all unit, integration, and CLI tests (Debug)
cmake --workflow --preset debug

# Optimized Release binary (build/release/cpp-grep)
cmake --workflow --preset release

# Sanitizer test runs (require Clang 18)
make asan        # AddressSanitizer + UndefinedBehaviorSanitizer
make tsan        # ThreadSanitizer

# Line coverage filtered to src/ and include/ (requires GCC 14+ and lcov)
make coverage

# Multi-stage Ubuntu 24.04 Docker build + smoke test
make docker
```

GitHub Actions runs blocking gates on every push and pull request: `Debug` and `Release` builds with CTest and Python benchmark harness tests, `ASan + UBSan`, `TSan`, and the multi-stage Docker build.

## CLI Usage

```text
cpp-grep <pattern> [OPTIONS]

Options:
  -d, --dir <path>          Root directory to scan (default: current directory)
  -t, --threads <n>         Worker thread count (default: 4)
  -r, --result-file <file>  Match output file path (default: grep.txt)
  -l, --log-file <file>     Diagnostic log file path (default: grep.log)
      --no-output           Skip both result and log file writes
      --no-result           Skip result file writes
      --no-log              Skip diagnostic log writes
  -h, --help                Show usage information
```

Example:

```bash
./build/release/cpp-grep "TODO" -d ./src -t 8 -r matches.txt -l scan.log
./build/release/cpp-grep "std::jthread" -d . -t 16 --no-output
```

## Project Structure

```text
include/        Public headers, data structures, and error code contracts
src/            CLI parser, parallel directory scanner, hybrid reader, and output formatters
tests/          Catch2 unit/integration suites, RAII temp fixtures, and CMake CLI checks
benchmark/      Stdlib-only dataset generator, randomized runner, SVG plotter, and baseline CSV/plots
docs/           Benchmark analyses and rejected optimization write-ups (OPTIMIZATIONS.md)
third_party/    Vendored single-header CLI parser (cxxopts)
```

## License

Released under the [MIT License](LICENSE).
