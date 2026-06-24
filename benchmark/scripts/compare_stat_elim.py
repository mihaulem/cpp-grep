"""Compare Optimization #2 (stat elimination) against baseline.

Loads baseline (50+30 iter) and new (20 iter) results, computes median scan_ms
for search-only scenarios, and prints comparison table.
"""
import csv
import math
import statistics
from collections import defaultdict
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
BASELINE_A = REPO / "roadmap-results" / "perf-roadmap-baseline" / "raw_results.csv"
BASELINE_B = REPO / "roadmap-results" / "perf-roadmap-baseline" / "raw_results_30it_rerun.csv"
NEW_RESULTS = REPO / "roadmap-results" / "perf-roadmap-stat-elimination" / "raw_results_20it.csv"

KEY_SCENARIOS = [
    ("normalized", "small_files"),
    ("normalized", "medium_files"),
    ("normalized", "large_files"),
    ("normalized_tree", "small_files_depth2"),
    ("normalized_tree", "small_files_depth4"),
    ("normalized_tree", "medium_files_depth2"),
    ("normalized_tree", "medium_files_depth4"),
    ("normalized_tree", "large_files_depth2"),
    ("normalized_tree", "large_files_depth4"),
    ("regime_based", "small_files"),
    ("regime_based", "medium_files"),
    ("regime_based", "large_files"),
]

THREADS = [1, 2, 4, 8, 16]


def load_csv(path: Path) -> list[dict]:
    """Load CSV rows, filtering to search-only mode only."""
    rows = []
    with open(path, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["mode"] == "search-only":
                row["scan_time_ms"] = float(row["scan_time_ms"])
                row["total_time_ms"] = float(row["time_sec"]) * 1000
                row["threads"] = int(row["threads"])
                rows.append(row)
    print(f"  Loaded {len(rows)} search-only rows from {path.name}")
    return rows


def median_keyed(rows: list[dict], suite: str, scenario: str, threads: int, field: str) -> float | None:
    vals = [
        float(r[field]) if field == "total_time_ms" else r[field]
        for r in rows
        if r["suite"] == suite and r["scenario"] == scenario and r["threads"] == threads
    ]
    if not vals:
        return None
    return statistics.median(vals)


def main():
    print("=== Optimization #2 (Stat Elimination) Comparison ===\n")
    print("      scan_ms comparison (scan time only, no I/O)\n")

    old_a = load_csv(BASELINE_A)
    old_b = load_csv(BASELINE_B)
    old_rows = old_a + old_b
    new_rows = load_csv(NEW_RESULTS)

    # --- scan_ms table ---
    meaningful = []
    for suite, scenario in KEY_SCENARIOS:
        for t in THREADS:
            old_m = median_keyed(old_rows, suite, scenario, t, "scan_time_ms")
            new_m = median_keyed(new_rows, suite, scenario, t, "scan_time_ms")
            if old_m is None or new_m is None:
                continue
            if old_m < 1.0 and new_m < 1.0:
                continue
            meaningful.append((suite, scenario, t, old_m, new_m))

    def sort_key(item):
        suite, scenario, t, old_m, new_m = item
        is_tree = 1 if "tree" in suite else 0
        is_depth4 = 1 if "depth4" in scenario else 0
        return (-is_tree, -is_depth4, -old_m)

    meaningful.sort(key=sort_key)

    print(f"{'Scenario':<44} {'T':>3} {'old_scan_ms':>10} {'new_scan_ms':>10} {'speedup':>8}")
    print("-" * 82)
    for suite, scenario, t, old_m, new_m in meaningful:
        label = f"{suite}/{scenario}"
        speedup = old_m / new_m if new_m > 0 else float("inf")
        print(f"{label:<44} {t:>3} {old_m:>10.1f} {new_m:>10.1f} {speedup:>7.2f}x")

    speedups = [o / n for _, _, _, o, n in meaningful if n > 0]
    if speedups:
        geo_mean = math.exp(sum(math.log(s) for s in speedups) / len(speedups))
        print(f"\n  Scenarios with meaningful scan (>1ms): {len(meaningful)}")
        print(f"  Geometric mean speedup:                {geo_mean:.2f}x")
        print(f"  Min/Max speedup:                       {min(speedups):.2f}x / {max(speedups):.2f}x")

    # --- total_time table (less useful since search dominates scan) ---
    print("\n\n      total_time comparison (scan + search, no I/O)\n")
    print(f"{'Scenario':<44} {'T':>3} {'old_total_ms':>10} {'new_total_ms':>10} {'speedup':>8}")
    print("-" * 82)
    total_meaningful = []
    for suite, scenario in KEY_SCENARIOS:
        for t in THREADS:
            old_m = median_keyed(old_rows, suite, scenario, t, "total_time_ms")
            new_m = median_keyed(new_rows, suite, scenario, t, "total_time_ms")
            if old_m is None or new_m is None:
                continue
            label = f"{suite}/{scenario}"
            speedup = old_m / new_m if new_m > 0 else float("inf")
            total_meaningful.append((label, t, old_m, new_m, speedup))

    total_meaningful.sort(key=lambda x: (-("tree" in x[0]), -("depth4" in x[0]), -x[2]))
    for label, t, old_m, new_m, speedup in total_meaningful:
        print(f"{label:<44} {t:>3} {old_m:>10.1f} {new_m:>10.1f} {speedup:>7.2f}x")

    total_geo = math.exp(sum(math.log(o / n) for _, _, o, n, _ in total_meaningful if n > 0) / len(total_meaningful))
    print(f"\n  Geometric mean total_time speedup:      {total_geo:.2f}x")


if __name__ == "__main__":
    main()
