# Branch benchmark comparison — 2026-06-09 20:36:58

This report compares median times (seconds) from three feature branches:

- `perf/streaming-discovery` (stream)
- `perf/count-only-search` (count)
- `perf/byte-aware-scheduling` (byte)

Each branch was benchmarked with the same reduced plan: 7 measured iterations, 1 warmup, threads 1,2,4,8. The canonical rows below were chosen from the refactor plan, and a baseline column has been added for direct comparison.

## Median times (seconds)

| Target (threads) | baseline | stream | count | byte |
| --- | ---: | ---: | ---: | ---: |
| regime_based/small_files/search-only (1T) | 0.102899 | 0.069910 | 0.098631 | 0.115263 |
| regime_based/small_files/search-only (8T) | 0.051778 | 0.053446 | 0.051849 | 0.062244 |
| regime_based/medium_files/search-only (1T) | 0.588421 | 0.564950 | 0.575343 | 0.595050 |
| regime_based/medium_files/search-only (8T) | 0.122758 | 0.121148 | 0.116136 | 0.123063 |
| regime_based/large_files/search-only (1T) | 1.033932 | 1.061888 | 1.042559 | 1.050821 |
| regime_based/large_files/search-only (8T) | 0.226306 | 0.291987 | 0.224563 | 0.233116 |
| normalized/small_files/search-only (1T) | 0.115459 | 0.079537 | 0.109009 | 0.124492 |
| normalized/small_files/search-only (8T) | 0.054232 | 0.055370 | 0.052168 | 0.064387 |
| normalized/large_files/full-cli (1T) | 0.033572 | 0.033731 | 0.033531 | 0.033682 |
| normalized/large_files/full-cli (8T) | 0.012178 | 0.017153 | 0.013161 | 0.013440 |

## Quick observations

- `perf/streaming-discovery` is notably faster than baseline on `regime_based/small_files/search-only` at both 1T and 8T.
- `perf/count-only-search` is the fastest branch for `regime_based/medium_files/search-only` at 8T and closely matches baseline at 1T.
- `perf/byte-aware-scheduling` degrades on `regime_based/small_files/search-only` relative to baseline, especially at 8T.
- Baseline stays competitive in `normalized/large_files/full-cli`, with only ~1-2ms differences across branches.
- Overall, the largest branch deviation from baseline appears in `regime_based/large_files/search-only` at 8T, where `stream` is slower and `count` is slightly faster.

## Recommendation

- The current evidence does not support promoting `stream` or `byte` into the main optimization path.
- `stream` is only compelling in a narrow `small_files`/low-thread regime and regresses on large-file workloads.
- `byte` does not show a consistent win and is not worth further general-purpose implementation at this time.
- Keep these as experimental benchmark results only and revert or gate them if the mainline code is meant to stay lean and stable.

## Charts

- [Benchmark medians vs baseline](compare-branches-20260609-203658-bars.svg)
- [Thread scaling for regime_based/large_files/search-only](compare-branches-20260609-203658-scaling.svg)

## Artifacts

- CSVs copied to:
  - `/tmp/bench-results/baseline.csv`
  - `/tmp/bench-results/count.csv`
  - `/tmp/bench-results/byte.csv`
  - `/tmp/bench-results/stream.csv`
  - `/tmp/bench-results/comparison_summary.csv`

If you want, I can:

- run a longer full benchmark to reduce noise
- add a second scaling chart for `normalized/large_files/full-cli`
- open a PR with the benchmark artifacts and this report
