# benchmark/scripts context

Purpose: dataset generation, benchmark execution, and plotting for `cpp-grep` performance work.

Files:
- `common.py`: shared helpers for JSON loading, command execution, directory creation, stdout parsing.
- `generate_data.py`: creates suite/scenario datasets and a unified expectation manifest.
- `run_benchmarks.py`: validates binary, runs warmups + measured mixed-plan iterations, writes one unified CSV.
- `plot_results.py`: turns unified CSV into dependency-free SVG plots.

Benchmark contract:
- Benchmarks expect CLI stdout to contain `Patterns count:`.
- `run_benchmarks.py` compares found matches against generated `expected.json`.
- Default binary path is `build/release/cpp-grep`; release-like build is enforced unless explicitly bypassed.

Method notes:
- Thread counts are configurable; default set is `1,2,4,8,16`.
- Warmups are not measured.
- All modes are benchmarked by default.
- Measured run order is shuffled across suite/scenario/mode/thread/iteration to reduce drift.

When editing:
- Keep scripts aligned with current CLI flags and stdout format.
- If benchmark modes or outputs change, update `benchmark/README.md` too.
