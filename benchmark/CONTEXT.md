# benchmark context

Purpose: performance-measurement area for `cpp-grep`.

Subdirs:
- `scripts/`: generate datasets, run benchmarks, plot results.
- `scenarios/`: JSON configs for dataset shape and needle.
- `data/`: generated benchmark corpus plus `expected.json`.
- `results/`: raw CSV measurements.
- `plots/`: rendered SVG charts.

Workflow:
1. Generate data from scenario config.
2. Run release binary across suites, scenarios, modes, and thread counts.
3. Validate found matches against expected counts from one unified manifest.
4. Plot balanced slim charts from one unified CSV.

Suites:
- `regime_based`: workload regimes (many small / few large files).
- `normalized`: same total bytes and matches across scenarios, flat layout.
- `normalized_tree`: same normalization as `normalized`, but files are scattered
  into nested directories (`tree_depth` 2 and 4 by default) to benchmark
  recursive scanning cost.

Scenario tree controls (optional):
- `tree_depth`: number of nested directory levels under the scenario root.
- `files_per_leaf`: target number of files per leaf directory.

Roadmap results:

`roadmap-results/` contains benchmark data for multiple optimization checkpoints:

- `perf-roadmap-baseline/` — baseline before any optimizations
- `perf-roadmap-post-adaptive/` — after adaptive chunk scheduling
- `perf-roadmap-post-search-opt/` — after search optimization
- `perf-roadmap-stat-elimination/` — after stat elimination (optimization #2)
- `perf-roadmap-bulk-read/` — after bulk-read (optimization #1)
- `perf-roadmap-final/` — combined optimizations
- `perf-bulk-read-mmap/`, `perf-bulk-read-chunked/`, `perf-bulk-read-threshold/` — individual bulk-read approach benchmarks

Comparison scripts (`benchmark/scripts/compare_results.py`) can evaluate optimization impact between any two result sets:

```bash
python3 benchmark/scripts/compare_results.py \
  benchmark/roadmap-results/perf-roadmap-baseline/raw_results.csv \
  benchmark/roadmap-results/perf-roadmap-final/raw_results.csv
```

When editing:
- Keep `README.md` and `scripts/` contract in sync.
- Treat stdout format from app as benchmark API.
