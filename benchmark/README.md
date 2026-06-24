# Benchmarks

This directory contains dataset generation, benchmark runs, and plot creation
for `cpp-grep`.

## Prerequisites
- A built Release `cpp-grep` binary (`build/release/cpp-grep` by default).
- Python 3.10+.

No third-party Python packages are required. The benchmark scripts use only the
standard library and emit SVG plots.

## Generate data
Default config:
`benchmark/scenarios/default.json`.

```bash
python3 benchmark/scripts/generate_data.py
```

Or with a custom config:

```bash
python3 benchmark/scripts/generate_data.py path/to/config.json
```

Generated layout:
- `benchmark/data/<suite>/<scenario>/...`
- `benchmark/data/expected.json`
- `benchmark/results/runs/<timestamp>/...` for benchmark run artifacts

The expectation manifest stores per-file expected matches plus per-scenario
summary totals.

## Config model
The default config contains three suites:

- `regime_based`: workload regimes such as many small files or few large files.
- `normalized`: same actual total bytes and same actual expected matches across
  scenarios, so comparisons isolate file-shape effects more tightly. Files are
  laid out flat in the scenario directory.
- `normalized_tree`: same normalization as `normalized` (identical total bytes
  and matches), but files are scattered into a nested directory tree. This suite
  exposes the cost of recursive directory traversal and is intended for
  benchmarking parallel scanning strategies. Each file-count class is generated
  twice: with `tree_depth: 2` and `tree_depth: 4`.

Scenario-level tree controls (optional, default flat):

- `tree_depth`: number of nested directory levels under the scenario root.
- `files_per_leaf`: target number of files stored in each leaf directory.

Example scenario config:

```json
{
  "files": 10000,
  "line_length": 80,
  "tree_depth": 4,
  "files_per_leaf": 6
}
```

Each run also measures three benchmark modes:

- `search-only`: no result/log writes (`--no-output`)
- `result-only`: result file only
- `full-cli`: result file + diagnostic log

## Typical workflow
```bash
cmake --preset release
cmake --build --preset release

python3 benchmark/scripts/generate_data.py
python3 benchmark/scripts/run_benchmarks.py
python3 benchmark/scripts/plot_results.py
```

## Run benchmarks
Writes one unified CSV to `benchmark/results/raw_results.csv` and stores per-run output artifacts under `benchmark/results/runs/<timestamp>/`.

```bash
python3 benchmark/scripts/run_benchmarks.py
```

Default behavior:
- runs both suites
- runs all three modes
- uses thread counts `1,2,4,8,16`
- shuffles the full cartesian measured plan of suite/scenario/mode/thread/iteration
- validates every run against `benchmark/data/expected.json`
- stores phase timings from CLI summary alongside end-to-end wall-clock time

Useful options:

```bash
python3 benchmark/scripts/run_benchmarks.py \
  --binary build/release/cpp-grep \
  --threads 1,2,4,8,16 \
  --iterations 100 \
  --warmups 3 \
  --modes search-only,result-only,full-cli
```

Use `--ordered` only if you intentionally want grouped execution instead of the
mixed randomized plan.

## Build plots
Reads `benchmark/results/raw_results.csv` and writes SVG plots under
`benchmark/plots/<suite>/`.

```bash
python3 benchmark/scripts/plot_results.py
```

Plot set:
- `time_by_mode_<scenario>.svg`
- `time_by_scenario_<mode>.svg`
- `speedup_overview.svg`

This is the balanced slim plot set:
- direct mode comparison within one scenario
- direct scenario comparison within one mode
- one suite-level speedup overview

## Compare runs
Compares canonical benchmark rows against a baseline CSV and prints median
`1T`, median `16T`, and `16T speedup` deltas.

```bash
python3 benchmark/scripts/compare_results.py \
  benchmark/full-run-20260531-130455/raw_results.csv \
  benchmark/compare-after-adaptive-chunk-20260531-163133/raw_results.csv
```

Use `--json` for machine-readable output.

## Notes
- Benchmarks treat CLI stdout label `Patterns count:` as part of the benchmark
  contract.
- Benchmarks also treat `Scan time:`, `Search time:`, `Result write time:`,
  and `Log write time:` as part of the CLI summary contract.
- Output-bearing runs write fresh result/log file paths per measured iteration.
- `end-to-end elapsed time` is the measured metric: process startup, CLI parse,
  scan, search, optional writes, and exit.

## Performance Documentation

See [PERF_BASELINE_AND_PROGRESS_2026-06-09.md](PERF_BASELINE_AND_PROGRESS_2026-06-09.md)
for comprehensive performance analysis, including:
- Official baseline (May 31, 2026)
- Optimization progress from the first performance loop (June 9, 2026)
- Experimental branches and decisions (what was kept and what was reverted)
