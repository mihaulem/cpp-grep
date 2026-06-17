# Parallel Directory Scan Plan — 2026-06-17

## Problem Statement

The new `normalized_tree` baseline confirms that `small_files` workloads are
scan-bound at high thread counts. In `normalized_tree/small_files_depth4` the
16-thread speedup is only **1.82x**, while the absolute time is dominated by
recursive directory traversal.

Current architecture:

```
read_cmdline_parameters
        ↓
collect_file_paths  ← single-threaded recursive scan
        ↓
process_files_with_thread_pool  ← parallel search
        ↓
write results
```

The serial `collect_file_paths` tail is the weakest seam. Parallelizing the
filesystem discovery phase should disproportionately help the many-small-files
scenarios without materially changing medium/large workloads, where content
search already dominates.

## Evidence from Baseline

Baseline: `benchmark/baseline-2026-06-17/raw_results.csv`.

`search-only` median summary:

| Suite | Scenario | 1T | 16T | Speedup |
| --- | --- | ---: | ---: | ---: |
| `normalized` | `small_files` | 0.1033s | 0.0466s | 2.22x |
| `normalized_tree` | `small_files_depth2` | 0.1198s | 0.0625s | 1.92x |
| `normalized_tree` | `small_files_depth4` | 0.1245s | 0.0684s | 1.82x |
| `regime_based` | `small_files` | 0.0950s | 0.0461s | 2.06x |
| `normalized` | `medium_files` | 0.0382s | 0.0122s | 3.14x |
| `regime_based` | `medium_files` | 0.5931s | 0.1094s | 5.42x |
| `regime_based` | `large_files` | 0.9745s | 0.1944s | 5.01x |

Observation: scenarios with few large files scale well; scenarios with many
small files do not. The deeper the directory tree, the worse the scaling.

## Goal

Introduce a parallel directory scanner that lets multiple threads discover files
concurrently, while preserving:

- identical discovered file set (filters, symlink rules, error semantics)
- deterministic output ordering
- thread-safety under TSAN
- backward-compatible CLI contract

## Design

### Integration Point

Keep the existing `process_files_with_thread_pool` unchanged. The parallel
scanner only replaces `collect_file_paths` (or becomes an alternative path
selected by a new internal flag). This limits blast radius:

```
read_cmdline_parameters
        ↓
collect_file_paths_parallel
        ↓
process_files_with_thread_pool
        ↓
write results
```

## Implementation Steps

### 1. Add Parallel Scan Types and Helpers

Files: `include/search_files.hpp`, `src/search_files.cpp`

- Add `ParallelScanState` and `ThreadLocalScanResult` structs.
- Add `handle_file_entry_thread_local(...)` — thread-safe variant that writes
  into the worker's local buffers instead of the shared `FsScanResult`.
- Keep `handle_file_entry` for the existing serial path.

### 2. Implement `collect_file_paths_parallel`

- Seed the queue with `root_dir` and set `pending_dirs = 1`.
- Spawn `worker_count` `std::jthread` workers.
- Worker loop:
  - **claim a chunk** of up to `MAX_DIRS_PER_CHUNK` directories (wait on CV while
    queue empty and `pending_dirs > 0`);
  - for each claimed directory:
    - iterate entries with `directory_iterator`, apply symlink rules;
    - collect subdirectories into a **local vector**;
    - collect accepted files into the thread-local file buffer;
  - **batch-push** the local subdirectory vector into the shared queue under one
    lock (`pending_dirs += count`, `notify_all` if new work appeared);
  - decrement `pending_dirs` by the number of processed directories;
  - if `pending_dirs` reaches zero, `notify_all` so sleeping workers exit.
- Join threads.
- Merge per-thread buffers into `FsScanResult`.
- Preserve root-directory error handling behavior from `collect_file_paths`.

### 3. Wire It Into `main.cpp`

- Add an internal toggle (compile-time or runtime) to choose between serial and
  parallel scan.
- By default use parallel scan when `threads_count > 1`.
- Pass the same `threads_count` used for file processing into the scanner.

### 4. Tests

- `test_scan_dir.cpp`: add cases proving parallel and serial scans produce the
  same file set and errors for flat/deep/symlink/permission layouts.
- `test_collect_file_paths.cpp`: add parallel variant.
- Run TSAN build (`make tsan`) to validate no data races.
- Run ASAN build (`make asan`) to catch leaks or use-after-free.

### 5. Benchmark-Driven Validation

Run the canonical comparison against `benchmark/baseline-2026-06-17`:

```bash
python3 benchmark/scripts/run_benchmarks.py
python3 benchmark/scripts/compare_results.py \
  benchmark/baseline-2026-06-17/raw_results.csv \
  benchmark/results/raw_results.csv
```

Success criteria:

- `normalized_tree/small_files_depth4/search-only` 16T speedup improves from
  1.82x toward at least 3.0x.
- `normalized/small_files/search-only` 16T speedup improves from 2.22x toward
  at least 3.0x.
- `regime_based/medium_files` and `large_files` do not regress by more than 5%.
- Correctness: all runs validate against `expected.json`.

### 6. Decide on Merge

If the parallel scan meets success criteria, make it the default for
`threads_count > 1` and remove the serial-only path. If it helps only a narrow
subset, gate it behind a heuristic (e.g., file count threshold or tree depth)
and keep the serial path as fallback.

## Expected Outcomes

| Scenario | Current 16T speedup | Target 16T speedup |
| --- | ---: | ---: |
| `normalized_tree/small_files_depth4/search-only` | 1.82x | 3.5–5.0x |
| `normalized_tree/small_files_depth2/search-only` | 1.92x | 3.0–4.0x |
| `normalized/small_files/search-only` | 2.22x | 3.0–3.5x |
| `regime_based/small_files/search-only` | 2.06x | 3.0–3.5x |
| `normalized/medium_files/search-only` | 3.14x | 3.0–3.5x (stable) |
| `regime_based/medium_files/search-only` | 5.42x | 5.0–5.5x (stable) |
| `regime_based/large_files/search-only` | 5.01x | 4.8–5.3x (stable) |

## Risks and Mitigations

| Risk | Mitigation |
| --- | --- |
| Sync overhead eats small-file gains | Use per-thread buffers; **batch-claim and batch-push directories**; benchmark before/after |
| Load imbalance across tree branches | Let workers steal directories dynamically from the shared queue |
| OS directory cache contention | Accept as environment cost; validate on cold vs warm cache |
| Memory allocator contention | Per-thread `FilePaths`/`errors` merged only at the end |
| Deterministic output broken | Sort final `FsScanResult.files` before processing |
| Race conditions | TSAN stage + targeted unit tests |
| Symlink rules change | Reuse existing `fs::symlink_status` logic exactly |
| Stack overflow on deep trees | Iterative worker loop, no additional recursion |

## Out of Scope

- Changing the search algorithm itself.
- Changing output formatting or deterministic ordering semantics.
- OS-specific async I/O (io_uring, Windows IOCP).
- Byte-aware scheduling (already evaluated and abandoned).


