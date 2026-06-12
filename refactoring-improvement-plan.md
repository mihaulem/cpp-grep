# Refactoring And Improvement Plan

## Goal

Document the cleanup work around search safety, CLI failure handling, deterministic output, CI/Docker behavior, and the latest local refactors. The project should remain a small C++20 CLI tool with predictable behavior on Linux, macOS, and Windows where platform APIs allow it.

## Completed Hardening

### Filesystem Scanning

- Use real filesystem status/iterator results instead of guessing access from permission bits.
- Use `std::filesystem::symlink_status` for child entries so nested symlink directories are skipped and cannot create recursion cycles.
- Keep root symlink-to-directory support by validating/scanning the root with resolved `std::filesystem::status`.
- Log broken symlinks and status failures as scan errors.
- Keep symlink-to-file handling conservative: only process entries that resolve to regular files and pass size/extension checks.

### CLI And Output Failures

- Print collected CLI parse/validation errors to `stderr`.
- Return `EXIT_FAILURE` for invalid CLI usage.
- Keep `--help` successful and independent of required pattern validation.
- Make `write_file` return `bool` so output open failures affect the process exit code.
- Return failure if either result-file or log-file writing fails.

### Deterministic Output

- Sort result files by matched line count descending, then filename ascending.
- Use stable worker ids instead of runtime-dependent thread-id hashes.
- Sort worker log groups by worker id.
- Sort per-worker log entries by match count descending, then file path ascending.

### Build, CI, Docker, And Ignore Rules

- Gate Catch2 and test targets behind `BUILD_TESTING`.
- Build the runtime Docker image with tests disabled.
- Ignore generated build trees, CMake/Ninja files, caches, logs, virtualenvs, compile commands, and benchmark artifacts.
- Add `CMakePresets.json` for repeatable local `debug`, `release`, `asan`, `tsan`, `ubsan`, and `coverage` builds.
- Add a thin `Makefile` task layer for common developer commands such as `make test`, `make docker`, and `make prepush`.
- Keep local coverage flexible by using the active `gcc`/`g++`, while requiring GCC major version 14 or newer.
- Pick a matching `gcov` tool for local coverage, and fail fast with a `GCOV_TOOL=gcov-<major> make coverage` hint if `gcc` and `gcov` versions do not match.
- Move CI jobs to `ubuntu:24.04`.
- Build and coverage jobs use `gcc-14`/`g++-14`.
- CI coverage capture uses `gcov-14` explicitly so `lcov` cannot accidentally pair GCC 14 objects with the system default `gcov`.
- Coverage capture is limited to project target object directories, then filtered to `src/` and `include/`, to avoid noisy Catch2/_deps capture.
- Clang-based jobs use `clang-18`/`clang++-18`; clang-tidy uses `clang-tidy-18`.
- Keep CI cache separation for Catch2 dependencies and compiler-specific ccache data.
- Build the Docker image on `ubuntu:24.04` with `gcc-14`/`g++-14`, and use `ubuntu:24.04` for the runtime stage.
- Run the TSAN job with a newer Clang runtime to avoid known old-runtime failures on newer GitLab runner kernels.
- Add a TSAN smoke check before `ctest`; if the sanitizer runtime itself fails with `unexpected memory mapping`, skip the optional TSAN job with an explicit message instead of reporting misleading test failures.

## Current Local Cleanup

### `ProcessFileResult` Shape

- Replace `std::optional<FileMatches> matched_lines` with direct `FileMatches matched_lines`.
- Keep `std::optional<ErrorLogEntry> error` as the single success/failure indicator.
- Return an empty `matched_lines` vector on file status/open errors.
- Remove the worker-loop optional guard for `matched_lines`.
- Move `result.matched_lines` directly into `local_results` on successful matches.

Rationale: an empty `FileMatches` already represents a successfully read file with no matches. The old double-optional design allowed invalid states such as success without match data or error with match data.

### Optional Access Cleanup

- Replace `result.error.value()` with `*result.error` after the existing `if (result.error)` guard.
- Eliminate `result.matched_lines.value()` completely by making `matched_lines` non-optional.
- Update tests to avoid unchecked optional access patterns.

### Test Infrastructure Stabilization

- Make `TempDir` create unique directories under the system temp directory instead of reusing fixed `/tmp` paths.
- Throw immediately if a temporary directory cannot be created, instead of silently continuing with a bad test fixture.
- Add move-safe cleanup for `TempDir` and `TempFile` so moved-from helpers do not delete the same path twice.
- Add `PermissionRestoreGuard` for permission-based tests so directories/files regain cleanup-friendly permissions before fixture destruction.
- Guard Linux-only includes and permission assertions with `__linux__` so non-Linux builds do not fail on test-only headers.

### C++20 Modernization

- Replace `std::sort(begin, end, comparator)` with `std::ranges::sort(container, comparator)` in output sorting code.
- Keep custom comparators because ordering mixes descending and ascending keys.
- Do not switch to `std::print`/`std::println` while the project is still C++20 and CI uses GCC 11.

### Main Function Readability

- Keep the `write_file` helper and writer lambdas.
- Type writer lambda parameters as `std::ofstream&` instead of `auto&` to make the contract explicit.
- Preserve the current behavior: if result or log file writing fails, the program exits with failure.

### Style Cleanup

- Use prefix increment (`++total_matches`, `++line_number`) where the previous value is not used.

## Test Coverage

### Existing Coverage

- Unit tests cover `process_file`, scanning, output formatting, CLI parameter parsing, and thread-pool behavior.
- Integration/CTest checks cover:
  - `--help`;
  - missing pattern;
  - invalid result-file path;
  - `--dir` pointing to a regular file.
- Symlink tests cover:
  - nested symlink directories are skipped;
  - symlink cycles do not recurse forever;
  - broken symlinks are logged;
  - root symlink directories remain scannable.

### Validation Commands

```bash
cmake --build build-review -j$(nproc)
ctest --test-dir build-review --output-on-failure
```

Latest local result for the current cleanup: all 6 CTest tests passed.

Before merging, also run:

```bash
git diff --check
rg -n "^(<<<<<<<|=======|>>>>>>>)" -g '!build*/' .
```

Optional Docker validation:

```bash
docker build -t cpp-grep-runtime-check .
docker run --rm cpp-grep-runtime-check --help
```

## Follow-Up Ideas

- Consider adding a legacy compiler compatibility job if GCC 11 support still matters after moving the main CI path to GCC 14.
- Consider small wrapper functions around result/log writing if `main.cpp` still feels too lambda-heavy.
- Consider `std::variant` or C++23 `std::expected` only if result/error contracts become more complex. The current direct `FileMatches` plus optional error is simpler for this CLI.

## Recent performance experiment conclusion

- `perf/streaming-discovery` (`stream`) and `perf/byte-aware-scheduling` (`byte`) were benchmarked against the existing baseline and `perf/count-only-search`.
- `stream` gives a narrow win in `regime_based/small_files/search-only` at low thread counts, and a small/neutral effect in `regime_based/medium_files/search-only` at 1-4 threads.
- `stream` regresses strongly on `regime_based/large_files/search-only`, especially at higher thread counts.
- `byte` does not produce a reliable general improvement and often degrades performance relative to baseline on small/medium file shapes.
- Recommendation: do not pursue `stream` or `byte` as general-purpose default optimization strategies. Treat them as experimental branches only, and revert or remove them from the mainline optimization plan unless a future use case specifically targets the narrow small/medium-file regime.

## Commit Guidance

- Commit this document if it is meant to be part of the MR context and useful for reviewers.
- Do not commit it if it is only a personal scratchpad for local cleanup.
- If committed, include it with the related refactor commit instead of creating a separate documentation-only commit.
