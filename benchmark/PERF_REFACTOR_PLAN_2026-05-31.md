# Performance Refactor Plan — 2026-05-31

## Problem Statement

`cpp-grep` now has a stable `Benchmark Baseline`, and the three runs tell a
consistent story:

- `small_files` scales poorly in both suites
- heavy `regime_based/medium_files` and `regime_based/large_files` scale much
  better, but still far below linear
- output modes add some cost, but the dominant drag is earlier in the run

The current `End-to-End Elapsed Time` benchmark is good for user-visible
regressions, but weak for diagnosis. The implementation also exposes a shallow
seam between serial discovery and parallel search, so the hottest part of the
many-small-files workload stays outside the threaded path.

## Current Status

The first optimization loop is complete:

- `Phase Timing` now reports `scan`, `search`, `result write`, and `log write`
  alongside `End-to-End Elapsed Time`
- worker count is capped by available work
- the redundant file `status()` check in the worker path is gone
- adaptive `Chunk Scheduling` replaced one-file-at-a-time claims

Observed effect versus the original `Full Default` reference:

- `small_files` improved meaningfully, especially at higher thread counts
- heavy `regime_based/medium_files` and `regime_based/large_files` improved a
  little more, but their main scaling limit did not move much
- `Phase Timing` now makes the next bottleneck explicit:
  `scan` stays largely flat while `search` is already much cheaper
- A dedicated progress snapshot exists in
  `benchmark/PERF_PROGRESS_2026-06-09.md`, with an SVG graph at
  `benchmark/perf-progress-2026-06-09.svg`.

This changes the refactor priority. The next likely wins are no longer in
worker micro-scheduling alone. They are in the serial discovery side of the
`Search Pipeline`.

## Optimization Results So Far

The best current local run is
`benchmark/compare-after-adaptive-chunk-20260531-163133/raw_results.csv`.

Against the official `Full Default` baseline:

| Case | Baseline 16T | Current best 16T | Delta |
| --- | ---: | ---: | ---: |
| `regime_based/small_files/search-only` | 0.0479s | 0.0343s | -28.4% |
| `regime_based/medium_files/search-only` | 0.1085s | 0.0990s | -8.8% |
| `regime_based/large_files/search-only` | 0.1976s | 0.1791s | -9.3% |
| `normalized/small_files/search-only` | 0.0490s | 0.0353s | -28.0% |

The shape is clear: small-file workloads improved the most, while medium and
large workloads improved modestly because their dominant cost remains content
search.

## Rejected Optimization

Do not reintroduce the attempted "reuse directory entry metadata as file task
metadata" optimization without a fresh benchmark reason.

The idea was to avoid a second OS metadata call per file by carrying information
from the directory walk into the later worker path. In practice this regressed
medium and large workloads. The likely reason is that those workloads are not
dominated by repeated metadata checks anymore; carrying a heavier task shape
through the pipeline added memory traffic and complexity while the hot path
remained file open/read/search.

The current policy is:

- keep the removed worker-side `status()` check out of the hot path
- keep discovery metadata minimal unless a benchmark shows it helps
- treat metadata reuse as a small-file-only experiment, not a general-purpose
  pipeline improvement

## Solution

Continue performance work, but narrow the target.

The project is still early enough in the curve that more optimization makes
sense. The benchmark evidence says the best remaining leverage is in deepening
the `Search Pipeline` around discovery and work-shape creation, not in
continuing to tweak output formatting or small worker-path details.

The next performance iteration should move toward one module that owns
discovery, work batching, worker scheduling, and aggregation. The goal is to
pull more of the many-small-files cost behind one seam, so the serial filesystem
walk can either shrink or overlap with search. A richer `Search Task` object
should be introduced only when a benchmarked strategy consumes its fields
directly.

## Commits

Completed:

1. Add end-to-end plus internal `Phase Timing` fields to the runtime summary
   model.
2. Add a benchmark harness path that captures `Phase Timing` in the unified CSV
   while keeping existing `End-to-End Elapsed Time` plots valid.
3. Add tests for `Phase Timing` emission and CSV persistence.
4. Delete the duplicate file metadata check from the worker path.
5. Cap worker count by available work and add tests for tiny workloads where
   extra threads add overhead but no leverage.
6. Replace one-file-at-a-time worker fetch with adaptive `Chunk Scheduling` and
   benchmark it specifically against the `small_files` scenarios.

Next iteration:

7. Add a machine-readable benchmark comparison helper that summarizes canonical
   rows from a unified CSV and prints deltas against the current `Benchmark
   Baseline`.
8. Add a focused benchmark target list to docs so future perf work always
   compares the same canonical rows first.
9. Add a streaming discovery-to-search pipeline.
10. Add byte-aware work scheduling for medium and large files.
11. Reduce per-line allocation and result materialization overhead in
    `process_file`.
12. Benchmark each strategy against the same canonical rows before combining
    changes.
13. Only after the pipeline refactor settles, evaluate whether deterministic
    output sorting should become a separate optimization target.

## Next Optimization Strategies

### 1. Streaming Discovery-To-Search Pipeline

Why this is a good next step:

`small_files` at 16 threads is now scan-bound. In the latest adaptive run,
`regime_based/small_files/search-only` spends about 21 ms in scan and only about
9.5 ms in search. Worker scheduling changes cannot remove the serial scan tail.

Implementation direction:

- introduce a bounded work queue between discovery and workers
- let discovery push accepted file paths as soon as they are found
- start workers immediately instead of waiting for the complete `FilePaths`
  vector
- keep deterministic output semantics by sorting/aggregating after workers
  finish, not by preserving discovery order during execution
- keep the existing batch-vector path as a fallback until benchmark results are
  stable

Expected improvement:

- reduces end-to-end latency for many-small-files workloads by overlapping scan
  with search
- should mainly improve `regime_based/small_files/search-only` and
  `normalized/small_files/search-only`
- should not materially change medium/large search time unless queue overhead is
  too high

Benchmark risk:

- queue contention can erase the benefit if each file is pushed one-by-one
- use small batches in the queue, not individual paths, if contention appears

### 2. Byte-Aware Work Scheduling

Why this is a good next step:

Current chunking schedules by file count. That helped small files, but it does
not know whether a chunk contains tiny files or very large files. The heavy
`regime_based` rows still spend 95-99% of elapsed time in `search`, so the next
heavy-workload win is better load balancing by estimated bytes, not more
metadata reuse.

Implementation direction:

- collect only cheap file size information during discovery, because size is
  already required for the max-file-size guard
- create chunk batches whose total estimated bytes are roughly similar
- keep `MAX_FILES_PER_CHUNK` as a guard for small-file contention
- benchmark file-count chunking versus byte-budget chunking before replacing the
  current adaptive scheduler

Expected improvement:

- improves tail latency when a worker receives disproportionately large files
- targets `regime_based/medium_files/search-only` and
  `regime_based/large_files/search-only`
- may also stabilize 8T/16T variance

Benchmark risk:

- carrying file size is only worth it if the scheduler uses it directly
- avoid a large `SearchTask` object with metadata that workers do not consume

### 3. Lower-Allocation File Processing

Why this is a good next step:

`process_file` currently reads line by line into `std::string` and stores full
matched lines. That is correct, but it can allocate heavily in match-dense runs.
For `search-only` mode, result and log files are disabled, but matched lines are
still materialized before later output decisions.

Implementation direction:

- pass output requirements into the search path, or split count-only search from
  result-collecting search
- in `--no-output` mode, count matches without storing matched line strings
- keep the existing result-collecting behavior for `result-only` and `full-cli`
- add tests that prove match counts stay identical between count-only and
  result-collecting modes

Expected improvement:

- reduces allocation and memory traffic in benchmark `search-only` mode
- most relevant for match-heavy scenarios and large files
- may improve both 1T and 16T because it reduces work inside each worker

Benchmark risk:

- this changes the internal search API, so tests must protect output-bearing
  modes from losing matched-line data
- if most time is raw file I/O, the gain may be modest

## Decision Document

- The official reference remains the `Full Default` run from `2026-05-31`.
- Reduced runs stay as development probes and not release-grade references.
- `End-to-End Elapsed Time` remains the primary external metric because it maps
  to user-visible CLI cost.
- `Phase Timing` is added as a diagnostic metric, not a replacement metric.
- The first deepening target remains the `Search Pipeline`, not output
  formatting.
- A `Search Task` representation is useful only if it serves a measured need,
  such as byte-aware scheduling or output-mode-aware search. It should not exist
  merely to carry metadata from discovery into execution.
- Benchmark-driven optimization should start with `small_files` overhead and
  heavy `regime_based` scaling, because together they expose the weakest and
  strongest current behavior.
- The current evidence says `scan` is now the clearest flat bottleneck in
  `small_files`, while worker-side tuning has become a secondary lever.
- The rejected metadata-carrying experiment says that a heavier task object is
  not automatically better. A `Search Task` should exist only when its fields are
  consumed by scheduling or execution.
- `Normalized Suite` remains important because it isolates file-shape effects.
- `Regime-Based Suite` remains important because it exposes realistic end-to-end
  leverage under large workloads.
- Output serialization is not the next optimization target unless later
  `Phase Timing` runs show `result write` or `log write` becoming a larger share
  of total runtime.

## Testing Decisions

- Good tests should validate observable behavior: discovered work, search
  results, logged errors, emitted timings, and benchmark CSV rows.
- Tests should not lock in thread interleavings or implementation-specific
  container shapes.
- Runtime tests should cover:
  worker-count capping, chunk scheduling, phase timing emission, and any future
  streaming or byte-aware work creation behavior.
- Benchmark harness tests should cover:
  unified CSV schema, phase-timing persistence, and baseline comparison output.
- Performance validation should compare medians against the current `Benchmark
  Baseline`, not single-run outliers.
- Future runtime tests should prefer end-to-end work-shape behavior over direct
  tests of internal scheduling helpers.

## Out of Scope

- Replacing the CLI contract
- Replacing deterministic result or log ordering semantics
- Rewriting the search algorithm itself
- OS-specific asynchronous I/O experiments
- Micro-optimizing output serialization before scan and scheduling costs are
  measured separately

## Further Notes

- `small_files` should get disproportionate attention early, because it is the
  clearest sign that metadata work and scheduling overhead dominate.
- `regime_based/medium_files` should stay the primary scaling headline, because
  it is heavy enough to be trustworthy while still cheaper than the full
  largest-case workload.
- `normalized/large_files/full-cli` should remain in the comparison set because
  it keeps output-bearing cost visible after compute-heavy optimizations land.
- `regime_based/small_files/search-only` should remain the canary row for scan
  and scheduling overhead.
- If a future change improves only `search_time` while `scan_time` stays flat,
  the project is likely pushing on the wrong part of the `Search Pipeline`.
- If a future change makes `regime_based/medium_files` or `large_files` slower
  while helping only `small_files`, treat that as a likely sign of overfitting
  the scheduler.
- A GitHub issue was not created because this repository is using GitLab and the
  `gh` CLI is not available in the environment. This document is the local
  issue-style replacement.
