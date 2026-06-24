# AGENTS.md — cpp-grep

## Build & Test

```bash
# Quick dev loop (configure + build + test in one step)
cmake --workflow --preset debug

# Or step by step
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

# Release (no tests)
cmake --workflow --preset release

# Sanitizer builds (require clang-18)
make asan    # AddressSanitizer + UBSan
make tsan    # ThreadSanitizer (non-blocking in CI)
make ubsan   # UBSan only

# Coverage (requires gcc-14 + lcov + matching gcov)
make coverage

# Pre-push gate (whitespace checks + debug tests + docker smoke)
make prepush
```

**Required order when changing code**: `make checks` → build → test (lint/typecheck not separate; clang-tidy is CI-only).

## Key Architecture

- **Library** `cppgrep_lib`: `src/{output_data,read_parameters,search_files}.cpp`
- **Executable** `cpp-grep`: `src/main.cpp` — links `cppgrep_lib`
- **Single include path**: `third_party/` then `include/`
- **Flow**: `read_cmdline_parameters` → `collect_file_paths` → `process_files_with_thread_pool` → `write_data_to_result_file` / `write_data_to_log_file` → `print_output_to_cmd`
- **Threading**: `std::jthread` + atomic index + adaptive chunk scheduling (`search_files.cpp:31-65`)
- **Search**: literal substring, non-overlapping match counting per line (no regex)

## Tests

```bash
ctest --output-on-failure          # all tests
ctest --preset debug -R unit_tests # just unit tests
ctest --preset debug -R integration_tests
```

- `unit_tests`: 9 files covering CLI parsing, scan, per-file search, thread pool, output formatting, stdout summary
- `integration_tests`: full pipeline smoke test
- CLI tests via CMake scripts (`tests/check_cli.cmake`): `cli_help`, `cli_missing_pattern`, `cli_invalid_result_file`, `cli_dir_is_file`
- RAII helpers: `TempDir`, `TempFile`, `PermissionRestoreGuard` in `tests/temp_utils.hpp`

## Conventions & Gotchas

- **C++20**, `CMAKE_CXX_EXTENSIONS OFF` — no GCC extensions
- **Error codes** are shared contract (`scan_err` namespace in `include/types.hpp:98-108`)
- **Output must be deterministic** — results sorted by match count desc, then filename asc
- **Hidden files/dirs are included** in scan (not skipped)
- **Symlinked dirs are NOT recursed**; symlinked files are resolved
- **Forbidden extensions**: `.o`, `.a`, `.so`, `.obj`, `.exe`, `.dll`, `.bin`, `.tmp`
- **`--no-output`** disables BOTH result and log files (not just one)
- **`MAX_FILE_SIZE`** = 101 MB (`search_files.hpp:5`)
- **`MAX_FILES_PER_CHUNK`** = 64 (`search_files.hpp:6`)

## CLI Summary Contract (parsed by benchmarks)

```
Patterns count:     <n>
Scan time:          <ms>
Search time:        <ms>
Result write time:  <ms>
Log write time:     <ms>
```

## Benchmark

```bash
cmake --preset release && cmake --build --preset release
python3 benchmark/scripts/generate_data.py
python3 benchmark/scripts/run_benchmarks.py
python3 benchmark/scripts/plot_results.py
```

- Python stdlib only, no third-party packages
- Three suites (`regime_based`, `normalized`, `normalized_tree`), three modes (`search-only`, `result-only`, `full-cli`), thread counts `1,2,4,8,16`
- `normalized_tree` keeps the same total bytes/matches as `normalized` but scatters files into nested directories (`tree_depth: 2` and `tree_depth: 4`) to stress parallel scanning
- Scenarios support optional `tree_depth` and `files_per_leaf` keys; omitting them keeps the old flat layout
- `run_benchmarks.py` discovers files recursively (`rglob("*.txt")`) so nested layouts work out of the box
- Mixed randomized plan (shuffled cartesian product)
- Results validated against `benchmark/data/expected.json`

Current reference baseline:

- `benchmark/baseline-2026-06-17/raw_results.csv` — 100 iterations, 3 warmups, all suites/modes/threads
- `benchmark/baseline-2026-06-17/plots/` — SVG charts from the baseline

Use `benchmark/scripts/compare_results.py` to compare a new run against it:

```bash
python3 benchmark/scripts/compare_results.py \
  benchmark/baseline-2026-06-17/raw_results.csv \
  benchmark/results/raw_results.csv
```

Benchmark script tests:

```bash
python3 -m unittest benchmark/tests/test_generate_data.py benchmark/tests/test_run_benchmarks.py
```

## CI

- GitLab CI, Ubuntu 24.04 base
- GCC 14 by default; clang-18 for sanitizer stages
- `ccache` configured; Catch2 fetched at configure time (v3.5.4)
- TSAN is `allow_failure` (known runner compat issue)
- Coverage filtered to `src/` and `include/` only

## Existing Context Files

CONTEXT.md files exist at root, `src/`, `include/`, `tests/`, `benchmark/` — they document design decisions per directory. They are gitignored (`.gitignore:92-93`) so edits stay local.

## Recent Optimization Work

Detailed writeup: [`docs/OPTIMIZATIONS.md`](docs/OPTIMIZATIONS.md)

**Optimization #2 — stat elimination** (`perf/stat-elimination` branch):
Replaced `fs::status(path)` with `directory_entry::status()` cached from iteration.
Scan speedup of 1.5–5.8× on nested directories by avoiding redundant filesystem stat calls.

**Optimization #1 — bulk-read threshold hybrid** (`perf/bulk-read-threshold` branch):
`process_file()` dispatches by file size: bulk-read + `string_view` scan for files ≤1 MB (Path A),
streaming `std::getline` for files >1 MB (Path B). Two alternative approaches (mmap, chunked) were
benchmarked and rejected (11.5× slower and worse-everywhere, respectively).
- 0.72–0.96× vs baseline (8–28% faster on small/medium files, near parity on large files)
- Peak per-thread memory capped at 1 MB (was unbounded up to 101 MB)
- Constant: `BULK_READ_THRESHOLD = 1 MB` in `include/search_files.hpp`
