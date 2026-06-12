# Performance Baseline and Optimization Progress — 2026-06-09

Comprehensive performance analysis combining the official baseline benchmark
with experimental optimization runs from the first performance loop.

---

## Part 1: Historical Baseline (2026-05-31)

This section captures three benchmark runs used as the first comparison
baseline for `cpp-grep` performance work.

### Baseline Runs

#### Small Reduced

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

#### Medium Reduced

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

#### Full Default (Official Baseline)

- Root: [benchmark/results/runs/full-run-20260531-130455](benchmark/results/runs/full-run-20260531-130455)
- CSV: [raw_results.csv](benchmark/results/runs/full-run-20260531-130455/raw_results.csv)
- Plots: [plots](benchmark/results/runs/full-run-20260531-130455/plots)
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

### Baseline Trends

- Bigger workloads improved the trustworthiness of the scaling numbers.
- `small_files` stayed the hardest shape for parallel speedup.
- `regime_based/medium_files` and `regime_based/large_files` benefited the most from more work per invocation.
- `normalized` runs remained useful for isolating file-shape effects, but the strongest end-to-end performance signal came from `regime_based` heavy scenarios.

### Initial Hotspot Hypothesis

Current benchmark evidence points to these likely hotspots:

1. Serial filesystem scan and metadata collection before worker threads start.
2. Per-file `status/open/read` overhead dominating `small_files`.
3. Thread creation and coordination overhead being large when per-file work is small.
4. Deterministic output sorting and writing adding a serial tail after parallel search.

---

## Part 2: Optimization Progress (2026-06-09)

This section compares the official `Full Default` baseline with the local
optimization runs produced during the first performance loop.

![16-thread performance progress](perf-progress-2026-06-09.svg)

### Compared Experimental Runs

| Label | CSV | Meaning |
| --- | --- | --- |
| **Baseline** | `benchmark/results/runs/full-run-20260531-130455/raw_results.csv` | Official default scenario reference |
| **After opt** | `benchmark/results/runs/compare-after-opt-20260531-134519/raw_results.csv` | Worker count cap plus redundant worker-side `status()` removal |
| **Chunk** | `benchmark/results/runs/compare-after-chunk-20260531-141527/raw_results.csv` | First chunk scheduling experiment |
| **Adaptive** | `benchmark/results/runs/compare-after-adaptive-chunk-20260531-163133/raw_results.csv` | Adaptive chunk scheduling and phase timing |

The progress table uses shared `search-only` rows that exist in every compared
run. Lower time is better.

### 16-Thread Progress

| Case | Baseline 16T | After opt | Chunk | Adaptive | Best delta |
| --- | ---: | ---: | ---: | ---: | ---: |
| `regime_based/small_files/search-only` | 0.0479s | 0.0359s | 0.0351s | 0.0343s | **-28.4%** |
| `regime_based/medium_files/search-only` | 0.1085s | 0.1081s | 0.1058s | 0.0990s | **-8.8%** |
| `regime_based/large_files/search-only` | 0.1976s | 0.1900s | 0.2551s | 0.1791s | **-9.3%** |
| `normalized/small_files/search-only` | 0.0490s | 0.0369s | 0.0372s | 0.0353s | **-28.0%** |

### 1-Thread Progress

| Case | Baseline 1T | After opt | Chunk | Adaptive | Best delta |
| --- | ---: | ---: | ---: | ---: | ---: |
| `regime_based/small_files/search-only` | 0.1008s | 0.0800s | 0.0803s | 0.0788s | **-21.8%** |
| `regime_based/medium_files/search-only` | 0.5726s | 0.5644s | 0.5739s | 0.5448s | **-4.9%** |
| `regime_based/large_files/search-only` | 0.9689s | 0.9458s | 0.9555s | 0.9401s | **-3.0%** |
| `normalized/small_files/search-only` | 0.1070s | 0.0877s | 0.0869s | 0.0856s | **-20.0%** |

### Progress Interpretation

- **Strongest wins in small files**: about 20-28% lower median elapsed time
  depending on thread count and suite.
- **Heavier workloads improved less**, which is expected because those rows spend most of their time reading and
  searching file contents.
- **First chunk experiment regressed** `regime_based/large_files` at 16 threads.
  The adaptive version recovered that regression and became the best measured
  version for all shared rows.
- **Scan-bound at scale**: The latest run's phase timing shows that `small_files` at 16 threads is now
  scan-bound: median scan time is about 21 ms, or roughly 60% of total elapsed
  time. More worker scheduling tweaks are unlikely to move that row much unless
  they also reduce discovery cost or overlap discovery with search.

### Latest Phase Snapshot

Measured from `benchmark/results/runs/compare-after-adaptive-chunk-20260531-163133/raw_results.csv`.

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

---

## Part 3: Experimental Branches — Status and Decisions

### Tried Strategies

Two additional experimental branches were created and benchmarked to explore
alternative optimization directions:

- **`perf/streaming-discovery` (codename: `stream`)**
  - Approach: producer-consumer pattern with overlapping filesystem discovery and search phases
  - Status: **Not pursued as mainline**

- **`perf/byte-aware-scheduling` (codename: `byte`)**
  - Approach: dynamic work distribution based on file size (byte count) rather than file count
  - Status: **Not pursued as mainline**

### Experimental Results

#### Stream (`perf/streaming-discovery`)

| Scenario | Thread count | Behavior |
| --- | ---: | --- |
| `regime_based/small_files` | 1-4 | Narrow win (overlapping discovery and search) |
| `regime_based/medium_files` | 1-4 | Small/neutral benefit |
| `regime_based/large_files` | All | **Strong regression**, especially at 8+ threads |
| Conclusion | — | **Abandoned: too narrow, breaks large-file workloads** |

Overhead from synchronization and producer-consumer coordination outweighed
the benefit of discovery overlap on anything larger than small-file regimes.

#### Byte (`perf/byte-aware-scheduling`)

| Scenario | Behavior |
| --- | --- |
| Small files | No reliable improvement vs. count-based |
| Medium files | Mixed results, often degrades performance |
| Large files | Does not solve scan-bound bottleneck |
| Conclusion | **Abandoned: not a general-purpose improvement** |

Byte-aware scheduling required up-front file size knowledge, which meant
paying the cost of additional metadata collection without yielding
compensating speedups.

### Final Decisions

✅ **Kept in mainline (from optimization loop 1):**
- Worker count cap tuning
- Removal of redundant worker-side `status()` calls
- Adaptive chunk scheduling for better cache locality
- Phase timing instrumentation

❌ **Reverted/Not merged:**
- `stream` branch: too much overhead, too narrow window of benefit
- `byte` branch: requires metadata lookups that don't justify themselves

📋 **Kept as experimental only** (branches not deleted):
- `perf/streaming-discovery`: potential future revisit if discovery becomes cheaper
- `perf/byte-aware-scheduling`: potential future revisit for specialized workloads

### Rationale

The adaptive chunk scheduling approach (best performer in the loop) gives:
- ~20-28% improvement on `small_files` across all thread counts
- ~8-9% improvement on `medium_files` and `large_files` at 16 threads
- Minimal regression on 1-thread cases
- No exotic synchronization overhead

Further optimization will likely require:
1. **Discovery overlap** (if we can reduce discovery cost below current ~21ms baseline)
2. **SIMD/vectorization** for search work itself
3. **File-size partitioning** with lazy metadata if justified by a specific use case

---

## Summary

**Baseline (May 31, 2026):**
- Official `Full Default` establishes the reference point
- Small-file workloads scale weakly (2.1x at 16T)
- Heavy workloads scale well (4-5x at 16T)
- Scan and thread coordination identified as key bottlenecks

**Progress (June 9, 2026):**
- Adaptive chunk scheduling delivers consistent improvements
- Small-files case improved ~25% across all thread counts
- Medium and large files improved ~8-9% at scale
- Scan remains the bottleneck at high thread counts for small files

**Going Forward:**
- Mainline now includes the best-performing optimizations from loop 1
- Experimental branches (`stream`, `byte`) preserved but not pursued further
- Next optimization loop should focus on discovery cost reduction or SIMD search
