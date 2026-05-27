import csv
import sys
from pathlib import Path

from common import (
    load_json,
    run_command,
    parse_found_count,
    ensure_dir,
)

CPP_GREP_BIN =  Path(__file__).parent.parent.parent / "build" / "cpp-grep"

THREADS = [1, 2, 4, 8, 16]
ITERATIONS = 100
WARMUP_RUNS = 3   


def main(config_path: Path) -> None:
    cfg = load_json(config_path)

    data_dir = Path(__file__).parent.parent / "data"
    expected_path = data_dir / "expected.json"
    if not expected_path.exists():
        raise FileNotFoundError(
            f"Expected data not found: {expected_path}. "
            "Run generate_data.py first."
        )
    expected = load_json(expected_path)

    bin_path = Path(CPP_GREP_BIN)
    if not bin_path.exists():
        raise FileNotFoundError(
            f"cpp-grep binary not found at {CPP_GREP_BIN}. "
            "Build the project first."
        )

    results_dir = Path(__file__).parent.parent / "results"
    ensure_dir(results_dir)

    csv_path = results_dir / "raw_results.csv"

    with open(csv_path, "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow([
            "scenario",
            "iteration",
            "threads",
            "files",
            "expected_matches",
            "found_matches",
            "time_sec",
        ])

        for scenario, sc in cfg["scenarios"].items():
            scenario_dir = data_dir / scenario
            files = list(scenario_dir.glob("*.txt"))

            expected_total = sum(
                expected[scenario][str(p)] for p in files
            )

            print(f"\n=== Scenario: {scenario} ===")

            for threads in THREADS:
                # -------------------------
                # WARM-UP (not measured)
                # -------------------------
                for _ in range(WARMUP_RUNS):
                    run_command([
                        str(bin_path),
                        cfg["needle"],
                        "--dir", str(scenario_dir),
                        "--threads", str(threads),
                    ])

                # -------------------------
                # MEASURED RUNS
                # -------------------------
                for iteration in range(1, ITERATIONS + 1):
                    cmd = [
                        str(bin_path),
                        cfg["needle"],
                        "--dir", str(scenario_dir),
                        "--threads", str(threads),
                    ]

                    stdout, elapsed = run_command(cmd)
                    found = parse_found_count(stdout)

                    if found != expected_total:
                        raise AssertionError(
                            f"Mismatch for {scenario} @ {threads} threads "
                            f"(expected {expected_total}, got {found})"
                        )

                    writer.writerow([
                        scenario,
                        iteration,
                        threads,
                        len(files),
                        expected_total,
                        found,
                        f"{elapsed:.6f}",
                    ])

                    print(
                        f"[{scenario}] iter={iteration} "
                        f"threads={threads} time={elapsed:.3f}s"
                    )

if __name__ == "__main__":
    default_config = Path(__file__).parent.parent / "scenarios/default.json"
    if len(sys.argv) == 1:
        main(default_config)
    elif len(sys.argv) == 2:
        main(Path(sys.argv[1]))
    else:
        print(f"Usage: generate_data.py <config.json> ({str(default_config)} by default)")
        sys.exit(1)
