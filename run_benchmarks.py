#!/usr/bin/env python3

import subprocess
import time
import json
import csv
from pathlib import Path

# -----------------------
# Configuration
# -----------------------

CPP_GREP_BIN = "./build/cpp-grep"   
DATA_DIR = Path("bench_data")
EXPECTED_FILE = DATA_DIR / "expected.json"

THREADS = [1, 2, 4, 8, 16]
PATTERN = "__CPP_GREP_NEEDLE__"

OUTPUT_CSV = Path("bench/results.csv")

# -----------------------
# Helpers
# -----------------------

def run_command(cmd):
    start = time.perf_counter()
    proc = subprocess.run(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True
    )
    elapsed = time.perf_counter() - start

    if proc.returncode != 0:
        raise RuntimeError(
        f"Command failed ({proc.returncode})\n"
        f"STDOUT:\n{proc.stdout}\n"
        f"STDERR:\n{proc.stderr}"
    )

    return proc.stdout, elapsed

def parse_found_count(output: str) -> int:
    """
    Expect cpp-grep to print something like:
    TOTAL_MATCHES=12345
    """
    for line in output.splitlines():
        if line.startswith("Patterns count:"):
            return int(line.split(":")[1])
    raise ValueError("Could not parse TOTAL_MATCHES")

# -----------------------
# Main
# -----------------------

def main():
    with open(EXPECTED_FILE) as f:
        expected = json.load(f)

    OUTPUT_CSV.parent.mkdir(exist_ok=True)

    with open(OUTPUT_CSV, "w", newline="") as csvfile:
        writer = csv.writer(csvfile)
        writer.writerow([
            "scenario",
            "iteration",
            "threads",
            "files",
            "expected_matches",
            "found_matches",
            "time_sec"
        ])

        SCENARIOS = ["small", "medium", "large"]
        ITERATIONS = 3
        WARMUP = 1

        for scenario in SCENARIOS:
            scenario_dir = DATA_DIR / scenario
            files = list(scenario_dir.rglob("*.txt"))
            expected_total = sum(
                expected[scenario][str(p)] for p in files
            )

            for i in range(ITERATIONS):
                for threads in THREADS:
                    cmd = [
                        CPP_GREP_BIN,
                        PATTERN,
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

                    if i < WARMUP:
                        continue

                    writer.writerow([
                        scenario,
                        i,
                        threads,
                        len(files),
                        expected_total,
                        found,
                        f"{elapsed:.4f}",
                    ])

                    print(
                        f"[{scenario}] measurement_id={i} threads=[{threads}] "
                        f"time={elapsed:.2f}s"
                    )

    print("Benchmarks completed.")

if __name__ == "__main__":
    main()
