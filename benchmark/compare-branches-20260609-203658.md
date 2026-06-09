# Branch benchmark comparison — 2026-06-09 20:36:58

This report compares median times (seconds) from three feature branches:

- `perf/streaming-discovery` (stream)
- `perf/count-only-search` (count)
- `perf/byte-aware-scheduling` (byte)

Each branch was benchmarked with the same reduced plan: 7 measured iterations, 1 warmup, threads 1,2,4,8,16. The canonical rows reported below were chosen from the refactor plan.

## Median times (seconds)

| Target (threads) | stream | count | byte |
| --- | ---: | ---: | ---: |
| regime_based/small_files/search-only (1T) | 0.107338 | 0.104414 | 0.103426 |
| regime_based/small_files/search-only (16T) | 0.054436 | 0.052327 | 0.052361 |
| regime_based/medium_files/search-only (1T) | 0.590331 | 0.603831 | 0.590835 |
| regime_based/medium_files/search-only (16T) | 0.114695 | 0.131922 | 0.112416 |
| regime_based/large_files/search-only (1T) | 1.047860 | 1.058635 | 1.040612 |
| regime_based/large_files/search-only (16T) | 0.216399 | 0.221854 | 0.222650 |
| normalized/small_files/search-only (1T) | 0.116452 | 0.120649 | 0.117546 |
| normalized/small_files/search-only (16T) | 0.053639 | 0.053563 | 0.054771 |
| normalized/large_files/full-cli (1T) | 0.034524 | 0.034197 | 0.036264 |
| normalized/large_files/full-cli (16T) | 0.012323 | 0.014040 | 0.014573 |

## Quick observations

- `perf/byte-aware-scheduling` and `perf/count-only-search` slightly beat `stream` on some `small_files` 1T numbers, but differences are small (~1-4%).
- `stream` shows improved 16T median for `medium_files` vs `count` (0.1147s vs 0.1319s) — a notable improvement for that row.
- `large_files` 1T numbers are similar across branches; 16T medians vary little.

## Artifacts

- CSVs copied to:
  - `benchmark/compare-after-streaming-20260609203658/raw_results.csv`
  - `benchmark/compare-after-count-20260609203658/raw_results.csv`
  - `benchmark/compare-after-byte-20260609203658/raw_results.csv`

If you want, I can:
- produce a plotted SVG comparison (small table chart)
- run a longer full-run (10 iterations) for any branch to reduce noise
- open a PR with the benchmark artifacts and this report
