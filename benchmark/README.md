# Benchmarks

This directory contains dataset generation, benchmark runs, and plot creation
for `cpp-grep`.

## Prerequisites
- A built `cpp-grep` binary (in the repo root or `build/cpp-grep`).
- **Python 3.10+** (for the scripts).

## Installation (Python dependencies) ✅
Create a virtual environment, activate it, and install required packages:

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install --upgrade pip
python -m pip install -r requirements.txt
```

If you need development/test tools, install:

```bash
# optional dev/test dependencies
python -m pip install -r dev-requirements.txt
# or
python -m pip install pytest
```

> Note: when the virtual environment is active use `python` (not `python3`) to run the scripts, e.g. `python benchmark/scripts/run_benchmarks.py`.  
> Add instructions to the project root `README.md` if you want these steps shown globally.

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

Data is written to `benchmark/data`, expectations to
`benchmark/data/expected.json`.

## Typical workflow
```bash
# build the binary
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# generate data, run benchmarks, build plots
python3 benchmark/scripts/generate_data.py
python3 benchmark/scripts/run_benchmarks.py
python3 benchmark/scripts/plot_results.py
```

## Run benchmarks
Writes results to `benchmark/results/raw_results.csv`.

```bash
python3 benchmark/scripts/run_benchmarks.py
```

## Build plots
Reads `benchmark/results/raw_results.csv` and saves plots to `benchmark/plots`.

```bash
python3 benchmark/scripts/plot_results.py
```
