# Performance Baseline Summary — 2026-05-31

This document captures three benchmark runs used as the first comparison
baseline for `cpp-grep` performance work.

## Runs

### Small Reduced

- CSV: `/tmp/cppgrep-bench-SB93uA/raw_results.csv`
- Purpose: validate the benchmark pipeline and get early trend lines
- Shape: reduced datasets, 5 measured iterations

`search-only` median summary:

| Suite | Scenario | 1 thread | 16 threads | Speedup |
| --- | --- | ---: | ---: | ---: |
| `regime_based` | `small_files` | `0.0037s` | `0.0029s` | `1.26x` |
| `regime_based` | `medium_files` | `0.0054s` | `0.0025s` | `2.15x` |
| `regime_based` | `large_files` | `0.0066s` | `0.0028s` | `2.36x` |
| `normalized` | `small_files` | `0.0132s` | `0.0074s` | `1.79x` |
| `normalized` | `medium_files` | `0.0080s` | `0.0032s` | `2.51x` |
| `normalized` | `large_files` | `0.0066s` | `0.0033s` | `2.00x` |

Notes:
- timings were so short that startup and measurement noise were still large
- output-mode overhead was hard to distinguish from noise

### Medium Reduced

- CSV: `/tmp/cppgrep-bench-medium-GGbIDU/raw_results.csv`
- Plots: `/tmp/cppgrep-bench-medium-GGbIDU/plots`
- Purpose: reduce noise and expose more realistic scaling
- Shape: larger reduced datasets, 7 measured iterations

`search-only` median summary:

| Suite | Scenario | 1 thread | 16 threads | Speedup |
| --- | --- | ---: | ---: | ---: |
| `regime_based` | `small_files` | `0.0118s` | `0.0061s` | `1.94x` |
| `regime_based` | `medium_files` | `0.0291s` | `0.0077s` | `3.77x` |
| `regime_based` | `large_files` | `0.0331s` | `0.0109s` | `3.04x` |
| `normalized` | `small_files` | `0.0355s` | `0.0133s` | `2.68x` |
| `normalized` | `medium_files` | `0.0223s` | `0.0059s` | `3.77x` |
| `normalized` | `large_files` | `0.0172s` | `0.0067s` | `2.59x` |

Notes:
- startup noise became smaller, especially for `medium_files` and `large_files`
- `small_files` still showed weak scaling
- `8T` and `16T` emerged as the best zone for most scenarios

### Full Default

- Root: [full-run-20260531-130455](/home/mimic/Documents/Coddding/cpp-grep/benchmark/full-run-20260531-130455)
- CSV: [raw_results.csv](/home/mimic/Documents/Coddding/cpp-grep/benchmark/full-run-20260531-130455/raw_results.csv)
- Plots: [plots](/home/mimic/Documents/Coddding/cpp-grep/benchmark/full-run-20260531-130455/plots)
- Purpose: true reference `Benchmark Baseline`
- Shape: exact `benchmark/scenarios/default.json`, 10 measured iterations

`search-only` median summary:

| Suite | Scenario | 1 thread | 16 threads | Speedup |
| --- | --- | ---: | ---: | ---: |
| `regime_based` | `small_files` | `0.1008s` | `0.0479s` | `2.10x` |
| `regime_based` | `medium_files` | `0.5726s` | `0.1085s` | `5.28x` |
| `regime_based` | `large_files` | `0.9689s` | `0.1976s` | `4.90x` |
| `normalized` | `small_files` | `0.1070s` | `0.0490s` | `2.18x` |
| `normalized` | `medium_files` | `0.0377s` | `0.0118s` | `3.18x` |
| `normalized` | `large_files` | `0.0266s` | `0.0073s` | `3.65x` |

Mode overhead at 1 thread:

| Suite | Scenario | `result/search` | `full/search` |
| --- | --- | ---: | ---: |
| `normalized` | `small_files` | `1.07x` | `1.12x` |
| `normalized` | `medium_files` | `1.11x` | `1.10x` |
| `normalized` | `large_files` | `1.17x` | `1.18x` |
| `regime_based` | `small_files` | `1.06x` | `1.12x` |
| `regime_based` | `medium_files` | `1.00x` | `1.00x` |
| `regime_based` | `large_files` | `1.00x` | `1.01x` |

Notes:
- `regime_based/medium_files` and `regime_based/large_files` finally exposed real scaling headroom
- output cost stayed visible in `normalized` runs, but was dwarfed by scan/read work in heavy `regime_based` runs

## Trends Across All Three Runs

- Bigger workloads improved the trustworthiness of the scaling numbers.
- `small_files` stayed the hardest shape for parallel speedup.
- `regime_based/medium_files` and `regime_based/large_files` benefited the most from more work per invocation.
- `normalized` runs remained useful for isolating file-shape effects, but the strongest end-to-end performance signal came from `regime_based` heavy scenarios.

## Hotspot Hypothesis

Current benchmark evidence points to these likely hotspots:

1. Serial filesystem scan and metadata collection before worker threads start.
2. Per-file `status/open/read` overhead dominating `small_files`.
3. Thread creation and coordination overhead being large when per-file work is small.
4. Deterministic output sorting and writing adding a serial tail after parallel search.

## What To Compare Later

If future work changes performance, compare at least these rows first:

- `regime_based/medium_files/search-only`
- `regime_based/large_files/search-only`
- `regime_based/small_files/search-only`
- `normalized/small_files/search-only`
- `normalized/large_files/full-cli`

These five rows cover:
- realistic heavy scaling
- many-small-files stress
- output-bearing overhead
- a normalized comparison point

## Recommendation

Use the `Full Default` run as the official `Benchmark Baseline`.
Keep the reduced runs as development probes, not release-grade references.
