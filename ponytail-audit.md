# Ponytail Audit — cpp-grep

Over-engineering findings, ranked biggest cut first.

---

`shrink` **Parallel directory scan** — Single-threaded `scan_dir` already works; filesystem scan is I/O-bound. Cut ~75 lines of condvar + deque + jthread + per-thread result merging. [src/search_files.cpp:158-248]

`shrink` **Adaptive chunk scheduling** — CAS loop + 4 functions (30 lines) for dynamic tail resizing (`worker_count*4` / `worker_count*2`). With `MAX_FILES_PER_CHUNK=64`, `fetch_add(64)` does the job. [src/search_files.cpp:29-68]

`shrink` **`has_forbidden_extension`** — `std::vector<std::string>` with dynamic allocation for 8 static strings. Use `std::array<std::string_view, 8>` — zero-allocation hot path. [src/search_files.cpp:13-16]

`yagni` **`PermissionRestoreGuard` move machinery** — Full move ctor + move assignment + self-check, but all 7 usages are direct construction. Delete move ops, keep destructor-only. [tests/temp_utils.hpp:87-125]

`shrink` **3 free comparator functions** — 15 lines in output_data.cpp, each used once. Use lambdas at call sites. [src/output_data.cpp:6-21]

`yagni` **`resolve_worker_count`** — 8 lines for `std::clamp(requested, size_t{1}, total_files)`. Inline at single call site. [src/search_files.cpp:19-27]

`yagni` **`clamp_chunk_size`** — 4-line wrapper around `std::min`/`std::max`. Inline (or moot if chunk scheduler cut). [src/search_files.cpp:28-29]

`shrink` **`#ifndef TYPES_HPP` + `#pragma once`** — Both guards. `#pragma once` is enough for GCC 14 and clang-18. [include/types.hpp:1-4]

`yagni` **`TempDir::ExistingPathTag`** — Private tag-dispatch struct for one internal constructor overload. Use a bare `int` tag or static factory. [tests/temp_utils.hpp:18-20]

`native` **`cxxopts` dependency** — ~2900-line vendored CLI parsing header for 6 simple flags. Consider manual argument loop (~40 lines) to remove dependency. Benefit is debatable given cxxopts is stable and already vendored. [third_party/cxxopts.hpp]

`delete` **`third_party/ponytail/`** — 80+ file submodule of a separate lazy-dev-mode tool. Dead weight if the mode is unused in this repo. [third_party/ponytail/]

`delete` **Transient benchmark planning docs** — PERF_PARALLEL_SCAN_PLAN, PERF_BASELINE_AND_PROGRESS, PERF_REFACTOR_PLAN, compare-branches-*. YaGNI — git history is the right place for speculative plans. Keep `docs/OPTIMIZATIONS.md` and `benchmark/README.md` (they document rejected approaches and reproduction steps). [benchmark/{PERF_PARALLEL_SCAN_PLAN,PERF_BASELINE_AND_PROGRESS,PERF_REFACTOR_PLAN,compare-branches-*}.md]

---

## Summary

| Scope | Lines removable | Dependencies removable |
|-------|-----------------|----------------------|
| `src/` + `include/` | ~120 | `cxxopts` (debatable) |
| `tests/` | ~15 (move machinery only) | — |
| `third_party/` | entire submodule | `ponytail/` |
| Transient docs | ~250 | — |
