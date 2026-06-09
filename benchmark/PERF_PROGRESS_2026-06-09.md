# Performance Progress - 2026-06-09

This document compares the official `Full Default` baseline with the local
optimization runs produced during the first performance loop.

![16-thread performance progress](perf-progress-2026-06-09.svg)

## Compared Runs

| Label | CSV | Meaning |
| --- | --- | --- |
| Baseline | `benchmark/full-run-20260531-130455/raw_results.csv` | Official default scenario reference |
| After opt | `benchmark/compare-after-opt-20260531-134519/raw_results.csv` | Worker count cap plus redundant worker-side `status()` removal |
| Chunk | `benchmark/compare-after-chunk-20260531-141527/raw_results.csv` | First chunk scheduling experiment |
| Adaptive | `benchmark/compare-after-adaptive-chunk-20260531-163133/raw_results.csv` | Adaptive chunk scheduling and phase timing |

The progress table uses shared `search-only` rows that exist in every compared
run. Lower time is better.

## 16-Thread Progress

| Case | Baseline 16T | After opt | Chunk | Adaptive | Best delta |
| --- | ---: | ---: | ---: | ---: | ---: |
| `regime_based/small_files/search-only` | 0.0479s | 0.0359s | 0.0351s | 0.0343s | -28.4% |
| `regime_based/medium_files/search-only` | 0.1085s | 0.1081s | 0.1058s | 0.0990s | -8.8% |
| `regime_based/large_files/search-only` | 0.1976s | 0.1900s | 0.2551s | 0.1791s | -9.3% |
| `normalized/small_files/search-only` | 0.0490s | 0.0369s | 0.0372s | 0.0353s | -28.0% |

## 1-Thread Progress

| Case | Baseline 1T | After opt | Chunk | Adaptive | Best delta |
| --- | ---: | ---: | ---: | ---: | ---: |
| `regime_based/small_files/search-only` | 0.1008s | 0.0800s | 0.0803s | 0.0788s | -21.8% |
| `regime_based/medium_files/search-only` | 0.5726s | 0.5644s | 0.5739s | 0.5448s | -4.9% |
| `regime_based/large_files/search-only` | 0.9689s | 0.9458s | 0.9555s | 0.9401s | -3.0% |
| `normalized/small_files/search-only` | 0.1070s | 0.0877s | 0.0869s | 0.0856s | -20.0% |

## Interpretation

- The strongest win is in `small_files`: about 20-28% lower median elapsed time
  depending on thread count and suite.
- Heavy `regime_based/medium_files` and `regime_based/large_files` improved less,
  which is expected because those rows spend most of their time reading and
  searching file contents.
- The first chunk experiment regressed `regime_based/large_files` at 16 threads.
  The adaptive version recovered that regression and became the best measured
  version for all shared rows.
- The latest run's phase timing shows that `small_files` at 16 threads is now
  scan-bound: median scan time is about 21 ms, or roughly 60% of total elapsed
  time. More worker scheduling tweaks are unlikely to move that row much unless
  they also reduce discovery cost or overlap discovery with search.

## Latest Phase Snapshot

Measured from `benchmark/compare-after-adaptive-chunk-20260531-163133/raw_results.csv`.

| Case | Threads | Median time | Scan | Search | Scan share | Search share |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `regime_based/small_files/search-only` | 1 | 0.0788s | 21.0ms | 53.0ms | 26.7% | 67.3% |
| `regime_based/small_files/search-only` | 16 | 0.0343s | 21.0ms | 9.5ms | 61.2% | 27.7% |
| `regime_based/medium_files/search-only` | 1 | 0.5448s | 2.0ms | 540.5ms | 0.4% | 99.2% |
| `regime_based/medium_files/search-only` | 16 | 0.0990s | 2.0ms | 94.5ms | 2.0% | 95.4% |
| `regime_based/large_files/search-only` | 1 | 0.9401s | 0.0ms | 937.5ms | 0.0% | 99.7% |
| `regime_based/large_files/search-only` | 16 | 0.1791s | 0.0ms | 176.5ms | 0.0% | 98.5% |
| `normalized/small_files/search-only` | 1 | 0.0856s | 21.0ms | 59.0ms | 24.5% | 68.9% |
| `normalized/small_files/search-only` | 16 | 0.0353s | 21.0ms | 10.5ms | 59.5% | 29.7% |

