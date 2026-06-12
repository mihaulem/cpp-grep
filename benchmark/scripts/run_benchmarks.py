import argparse
import csv
import os
import random
from datetime import datetime
from pathlib import Path

from common import benchmark_root, default_data_root, ensure_dir, load_json, parse_summary_output, run_command

REPO_ROOT = benchmark_root(__file__).parent
CPP_GREP_BIN = REPO_ROOT / "build" / "release" / "cpp-grep"
DEFAULT_CONFIG_PATH = Path(__file__).resolve().parent.parent / "scenarios" / "default.json"
DEFAULT_DATA_ROOT = default_data_root(__file__)
DEFAULT_RUNS_ROOT = Path(__file__).resolve().parent.parent / "results" / "runs"
RESULT_COLUMNS = [
    "suite",
    "scenario",
    "mode",
    "iteration",
    "threads",
    "files",
    "expected_matches",
    "found_matches",
    "time_sec",
    "scan_time_ms",
    "search_time_ms",
    "result_write_time_ms",
    "log_write_time_ms",
]

THREADS = [1, 2, 4, 8, 16]
ITERATIONS = 100
WARMUP_RUNS = 3
BENCHMARK_MODES = ("search-only", "result-only", "full-cli")


def parse_threads(value: str) -> list[int]:
    threads = [int(item.strip()) for item in value.split(",") if item.strip()]
    if not threads:
        raise ValueError("threads list must not be empty")
    if any(thread_count <= 0 for thread_count in threads):
        raise ValueError("thread counts must be >= 1")
    return threads


def parse_modes(value: str) -> list[str]:
    modes = [item.strip() for item in value.split(",") if item.strip()]
    if not modes:
        raise ValueError("modes list must not be empty")
    unknown = [mode for mode in modes if mode not in BENCHMARK_MODES]
    if unknown:
        raise ValueError(f"unknown benchmark modes: {', '.join(unknown)}")
    return modes


def validate_benchmark_binary(bin_path: Path, allow_non_release: bool) -> None:
    if not bin_path.exists():
        raise FileNotFoundError(
            f"cpp-grep binary not found at {bin_path}. "
            "Build a Release binary first or pass --binary."
        )
    if not os.access(bin_path, os.X_OK):
        raise PermissionError(f"cpp-grep binary is not executable: {bin_path}")

    cache_path = bin_path.parent / "CMakeCache.txt"
    if allow_non_release or not cache_path.exists():
        return

    cache = cache_path.read_text(encoding="utf-8", errors="ignore")
    if "--coverage" in cache:
        raise RuntimeError(
            f"{bin_path} was built with coverage instrumentation. "
            "Use a clean Release build or pass --allow-non-release intentionally."
        )
    if "ENABLE_SANITIZERS:BOOL=ON" in cache:
        raise RuntimeError(
            f"{bin_path} was built with sanitizers enabled. "
            "Use a clean Release build or pass --allow-non-release intentionally."
        )
    if "CMAKE_BUILD_TYPE:STRING=Release" not in cache:
        raise RuntimeError(
            f"{bin_path} does not look like a Release build. "
            "Use build/release/cpp-grep, pass --binary, or pass --allow-non-release intentionally."
        )


def build_run_plan(
    scenario_pairs: list[tuple[str, str]],
    modes: list[str],
    threads: list[int],
    iterations: int,
    shuffle: bool,
    seed: int,
) -> list[dict[str, int | str]]:
    plan = [
        {
            "suite": suite_name,
            "scenario": scenario_name,
            "mode": mode,
            "threads": thread_count,
            "iteration": iteration,
        }
        for suite_name, scenario_name in scenario_pairs
        for mode in modes
        for thread_count in threads
        for iteration in range(1, iterations + 1)
    ]
    if shuffle:
        random.Random(seed).shuffle(plan)
    return plan


def output_args_for_mode(mode: str, output_dir: Path, run_label: str) -> list[str]:
    result_path = output_dir / f"{run_label}_grep.txt"
    log_path = output_dir / f"{run_label}_grep.log"

    if mode == "search-only":
        return ["--no-output"]
    if mode == "result-only":
        return [
            "--result-file",
            str(result_path),
            "--log-file",
            str(log_path),
            "--no-log",
        ]
    if mode == "full-cli":
        return [
            "--result-file",
            str(result_path),
            "--log-file",
            str(log_path),
        ]
    raise ValueError(f"Unknown benchmark mode: {mode}")


def collect_scenarios(config: dict) -> list[tuple[str, str]]:
    return [
        (suite_name, scenario_name)
        for suite_name, suite_config in config["suites"].items()
        for scenario_name in suite_config["scenarios"]
    ]


def load_expected_manifest(config: dict, data_root: Path) -> dict:
    expected = load_json(data_root / "expected.json")
    if expected.get("needle") != config["needle"]:
        raise ValueError("Config needle and expected manifest needle differ")
    return expected


def build_scenario_catalog(config: dict, expected: dict, data_root: Path) -> dict[tuple[str, str], dict]:
    catalog: dict[tuple[str, str], dict] = {}

    for suite_name, scenario_name in collect_scenarios(config):
        scenario_dir = data_root / suite_name / scenario_name
        # Scenario contents are immutable during one benchmark run, so cache
        # directory metadata once instead of re-globbing on every iteration.
        files = sorted(scenario_dir.glob("*.txt"))
        if not files:
            raise FileNotFoundError(f"No benchmark files found for scenario: {scenario_dir}")

        catalog[(suite_name, scenario_name)] = {
            "dir": scenario_dir,
            "file_count": len(files),
            "expected_matches": expected["suites"][suite_name][scenario_name]["summary"]["expected_matches"],
        }

    return catalog


def build_command(
    bin_path: Path,
    needle: str,
    scenario_dir: Path,
    thread_count: int,
    mode: str,
    output_dir: Path,
    run_label: str,
) -> list[str]:
    return [
        str(bin_path),
        needle,
        "--dir",
        str(scenario_dir),
        "--threads",
        str(thread_count),
        *output_args_for_mode(mode, output_dir, run_label),
    ]


def main(
    config_path: Path,
    bin_path: Path,
    threads: list[int],
    iterations: int,
    warmups: int,
    shuffle_runs: bool,
    allow_non_release: bool,
    modes: list[str] | None = None,
    data_root: Path | None = None,
    results_path: Path | None = None,
    runs_root: Path | None = None,
    env: dict[str, str] | None = None,
) -> None:
    config = load_json(config_path)
    data_root = data_root or DEFAULT_DATA_ROOT
    expected = load_expected_manifest(config, data_root)

    bin_path = bin_path.resolve()
    validate_benchmark_binary(bin_path, allow_non_release)

    results_path = results_path or (Path(__file__).parent.parent / "results" / "raw_results.csv")
    runs_root = runs_root or results_path.parent / "runs"
    ensure_dir(results_path.parent)
    ensure_dir(runs_root)
    modes = modes or list(BENCHMARK_MODES)
    scenario_catalog = build_scenario_catalog(config, expected, data_root)

    measured_plan = build_run_plan(
        scenario_pairs=list(scenario_catalog),
        modes=modes,
        threads=threads,
        iterations=iterations,
        shuffle=shuffle_runs,
        seed=config["seed"],
    )
    warmup_plan = build_run_plan(
        scenario_pairs=list(scenario_catalog),
        modes=modes,
        threads=threads,
        iterations=warmups,
        shuffle=False,
        seed=config["seed"],
    )

    run_root = runs_root / datetime.now().strftime("run-%Y%m%d-%H%M%S-%f")
    ensure_dir(run_root)

    with results_path.open("w", newline="", encoding="utf-8") as csv_file:
        writer = csv.writer(csv_file)
        writer.writerow(RESULT_COLUMNS)

        output_root = run_root

        def run_plan(plan: list[dict[str, int | str]], measured: bool) -> None:
            for entry in plan:
                suite_name = str(entry["suite"])
                scenario_name = str(entry["scenario"])
                mode = str(entry["mode"])
                iteration = int(entry["iteration"])
                thread_count = int(entry["threads"])

                scenario_info = scenario_catalog[(suite_name, scenario_name)]
                scenario_dir = scenario_info["dir"]
                expected_total = scenario_info["expected_matches"]
                run_label = (
                    f"{suite_name}_{scenario_name}_{mode}_t{thread_count}_i{iteration}"
                ).replace("/", "_")
                output_dir = output_root / suite_name / scenario_name
                ensure_dir(output_dir)

                cmd = build_command(
                    bin_path,
                    config["needle"],
                    scenario_dir,
                    thread_count,
                    mode,
                    output_dir,
                    run_label,
                )

                stdout, elapsed = run_command(cmd, env=env)
                summary = parse_summary_output(stdout)
                found = summary["found_matches"]

                if found != expected_total:
                    raise AssertionError(
                        f"Mismatch for {suite_name}/{scenario_name} @ {thread_count} threads "
                        f"in mode {mode} (expected {expected_total}, got {found})"
                    )

                if measured:
                    writer.writerow(
                        [
                            suite_name,
                            scenario_name,
                            mode,
                            iteration,
                            thread_count,
                            scenario_info["file_count"],
                            expected_total,
                            found,
                            f"{elapsed:.6f}",
                            summary["scan_time_ms"],
                            summary["search_time_ms"],
                            summary["result_write_time_ms"],
                            summary["log_write_time_ms"],
                        ]
                    )
                    print(
                        f"[{suite_name}/{scenario_name}] mode={mode} "
                        f"iter={iteration} threads={thread_count} time={elapsed:.3f}s"
                    )

        run_plan(warmup_plan, measured=False)
        run_plan(measured_plan, measured=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Run cpp-grep benchmarks.")
    parser.add_argument("config", nargs="?", type=Path, default=DEFAULT_CONFIG_PATH)
    parser.add_argument(
        "--binary",
        type=Path,
        default=CPP_GREP_BIN,
        help=f"cpp-grep binary path (default: {CPP_GREP_BIN})",
    )
    parser.add_argument(
        "--threads",
        default=",".join(str(item) for item in THREADS),
        help="Comma-separated thread counts.",
    )
    parser.add_argument("--iterations", type=int, default=ITERATIONS)
    parser.add_argument("--warmups", type=int, default=WARMUP_RUNS)
    parser.add_argument(
        "--ordered",
        action="store_true",
        help="Run the measured plan in grouped order instead of shuffled order.",
    )
    parser.add_argument(
        "--modes",
        default=",".join(BENCHMARK_MODES),
        help="Comma-separated benchmark modes.",
    )
    parser.add_argument(
        "--allow-non-release",
        action="store_true",
        help="Allow Debug, sanitizer, or coverage-instrumented binaries.",
    )
    parser.add_argument(
        "--run-root",
        type=Path,
        default=DEFAULT_RUNS_ROOT,
        help="Root directory for per-run output artifacts (default: benchmark/results/runs).",
    )
    args = parser.parse_args()

    if args.iterations <= 0:
        raise ValueError("--iterations must be >= 1")
    if args.warmups < 0:
        raise ValueError("--warmups must be >= 0")

    main(
        config_path=args.config,
        bin_path=args.binary,
        threads=parse_threads(args.threads),
        iterations=args.iterations,
        warmups=args.warmups,
        shuffle_runs=not args.ordered,
        allow_non_release=args.allow_non_release,
        modes=parse_modes(args.modes),
        runs_root=args.run_root,
    )
