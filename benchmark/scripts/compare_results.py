import argparse
import csv
import json
import statistics
from pathlib import Path

CANONICAL_ROWS = [
    ("regime_based", "small_files", "search-only"),
    ("regime_based", "medium_files", "search-only"),
    ("regime_based", "large_files", "search-only"),
    ("normalized", "small_files", "search-only"),
    ("normalized", "large_files", "full-cli"),
    ("normalized_tree", "small_files_depth4", "search-only"),
    ("normalized_tree", "small_files_depth2", "search-only"),
]


def load_rows(path: Path) -> list[dict[str, str]]:
    with path.open("r", encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def median_metric(rows: list[dict[str, str]], metric: str, optional: bool = False) -> float | None:
    values = [float(row[metric]) for row in rows if metric in row and row[metric] != ""]
    if not values:
        if optional:
            return None
        raise ValueError(f"No values for metric {metric}")
    return float(statistics.median(values))


def rows_for_case(rows: list[dict[str, str]], suite: str, scenario: str, mode: str, threads: int) -> list[dict[str, str]]:
    filtered = [
        row
        for row in rows
        if row["suite"] == suite
        and row["scenario"] == scenario
        and row["mode"] == mode
        and int(row["threads"]) == threads
    ]
    if not filtered:
        raise ValueError(f"Missing rows for {suite}/{scenario}/{mode} @ {threads}T")
    return filtered


def has_case(rows: list[dict[str, str]], suite: str, scenario: str, mode: str) -> bool:
    return any(
        row["suite"] == suite and row["scenario"] == scenario and row["mode"] == mode
        for row in rows
    )


def summarize_case(rows: list[dict[str, str]], suite: str, scenario: str, mode: str) -> dict[str, float]:
    rows_1t = rows_for_case(rows, suite, scenario, mode, 1)
    rows_16t = rows_for_case(rows, suite, scenario, mode, 16)

    summary = {
        "time_1t_sec": median_metric(rows_1t, "time_sec"),
        "time_16t_sec": median_metric(rows_16t, "time_sec"),
        "scan_1t_ms": median_metric(rows_1t, "scan_time_ms", optional=True),
        "scan_16t_ms": median_metric(rows_16t, "scan_time_ms", optional=True),
        "search_1t_ms": median_metric(rows_1t, "search_time_ms", optional=True),
        "search_16t_ms": median_metric(rows_16t, "search_time_ms", optional=True),
        "result_write_1t_ms": median_metric(rows_1t, "result_write_time_ms", optional=True),
        "result_write_16t_ms": median_metric(rows_16t, "result_write_time_ms", optional=True),
        "log_write_1t_ms": median_metric(rows_1t, "log_write_time_ms", optional=True),
        "log_write_16t_ms": median_metric(rows_16t, "log_write_time_ms", optional=True),
    }
    summary["speedup_16t"] = summary["time_1t_sec"] / summary["time_16t_sec"]
    return summary


def percent_delta(candidate_value: float | None, baseline_value: float | None) -> float | None:
    if candidate_value is None or baseline_value is None:
        return None
    if baseline_value == 0:
        return 0.0 if candidate_value == 0 else float("inf")
    return ((candidate_value - baseline_value) / baseline_value) * 100.0


def summarize_comparison(
    baseline_rows: list[dict[str, str]],
    candidate_rows: list[dict[str, str]],
    canonical_rows: list[tuple[str, str, str]] | None = None,
) -> list[dict[str, object]]:
    canonical_rows = canonical_rows or CANONICAL_ROWS
    summary: list[dict[str, object]] = []

    for suite, scenario, mode in canonical_rows:
        if not has_case(baseline_rows, suite, scenario, mode) or not has_case(candidate_rows, suite, scenario, mode):
            continue

        baseline = summarize_case(baseline_rows, suite, scenario, mode)
        candidate = summarize_case(candidate_rows, suite, scenario, mode)
        delta = {
            "time_1t_pct": percent_delta(candidate["time_1t_sec"], baseline["time_1t_sec"]),
            "time_16t_pct": percent_delta(candidate["time_16t_sec"], baseline["time_16t_sec"]),
            "speedup_16t_pct": percent_delta(candidate["speedup_16t"], baseline["speedup_16t"]),
            "scan_1t_pct": percent_delta(candidate["scan_1t_ms"], baseline["scan_1t_ms"]),
            "scan_16t_pct": percent_delta(candidate["scan_16t_ms"], baseline["scan_16t_ms"]),
            "search_1t_pct": percent_delta(candidate["search_1t_ms"], baseline["search_1t_ms"]),
            "search_16t_pct": percent_delta(candidate["search_16t_ms"], baseline["search_16t_ms"]),
            "result_write_1t_pct": percent_delta(
                candidate["result_write_1t_ms"], baseline["result_write_1t_ms"]
            ),
            "result_write_16t_pct": percent_delta(
                candidate["result_write_16t_ms"], baseline["result_write_16t_ms"]
            ),
            "log_write_1t_pct": percent_delta(candidate["log_write_1t_ms"], baseline["log_write_1t_ms"]),
            "log_write_16t_pct": percent_delta(candidate["log_write_16t_ms"], baseline["log_write_16t_ms"]),
        }
        summary.append(
            {
                "suite": suite,
                "scenario": scenario,
                "mode": mode,
                "baseline": baseline,
                "candidate": candidate,
                "delta": delta,
            }
        )

    if not summary:
        raise ValueError("No shared canonical benchmark rows found between baseline and candidate CSVs")

    return summary


def format_optional_pct(value: float | None) -> str:
    if value is None:
        return "n/a"
    return f"{value:+.1f}%"


def print_text_summary(summary: list[dict[str, object]]) -> None:
    print("case | 1T | 16T | speedup | deltas")
    print("--- | --- | --- | --- | ---")
    for row in summary:
        baseline = row["baseline"]
        candidate = row["candidate"]
        delta = row["delta"]
        print(
            f"{row['suite']}/{row['scenario']}/{row['mode']} | "
            f"1T {baseline['time_1t_sec']:.4f}s -> {candidate['time_1t_sec']:.4f}s ({delta['time_1t_pct']:+.1f}%) | "
            f"16T {baseline['time_16t_sec']:.4f}s -> {candidate['time_16t_sec']:.4f}s ({delta['time_16t_pct']:+.1f}%) | "
            f"speedup {baseline['speedup_16t']:.2f}x -> {candidate['speedup_16t']:.2f}x ({delta['speedup_16t_pct']:+.1f}%) | "
            f"scan1T {format_optional_pct(delta['scan_1t_pct'])}, search1T {format_optional_pct(delta['search_1t_pct'])}"
        )


def default_label(path: Path) -> str:
    parent = path.parent.name
    if parent and parent != ".":
        return parent
    return path.stem


def summarize_many(
    baseline_path: Path,
    candidate_paths: list[Path],
    labels: list[str] | None = None,
) -> list[dict[str, object]]:
    baseline_rows = load_rows(baseline_path)
    labels = labels or [default_label(path) for path in candidate_paths]
    if len(labels) != len(candidate_paths):
        raise ValueError("--labels count must match candidate CSV count")

    comparisons = []
    for label, candidate_path in zip(labels, candidate_paths):
        candidate_rows = load_rows(candidate_path)
        comparisons.append(
            {
                "label": label,
                "path": str(candidate_path),
                "summary": summarize_comparison(baseline_rows, candidate_rows),
            }
        )
    return comparisons


def print_many_summary(comparisons: list[dict[str, object]]) -> None:
    for comparison in comparisons:
        print(f"## {comparison['label']}")
        print_text_summary(comparison["summary"])
        print()

    print("## 16T Progression")
    print("case | " + " | ".join(str(comparison["label"]) for comparison in comparisons))
    print("--- | " + " | ".join("---:" for _ in comparisons))

    cases = [
        (
            row["suite"],
            row["scenario"],
            row["mode"],
        )
        for row in comparisons[0]["summary"]
    ]
    for suite, scenario, mode in cases:
        values = []
        for comparison in comparisons:
            matching = [
                row
                for row in comparison["summary"]
                if row["suite"] == suite and row["scenario"] == scenario and row["mode"] == mode
            ]
            if not matching:
                values.append("n/a")
                continue
            row = matching[0]
            candidate = row["candidate"]
            delta = row["delta"]
            values.append(f"{candidate['time_16t_sec']:.4f}s ({delta['time_16t_pct']:+.1f}%)")

        print(f"{suite}/{scenario}/{mode} | " + " | ".join(values))


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Compare canonical benchmark rows against a baseline CSV.")
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path, nargs="+")
    parser.add_argument("--json", action="store_true", dest="json_output")
    parser.add_argument(
        "--labels",
        help="Comma-separated labels for candidate CSVs, in the same order.",
    )
    args = parser.parse_args(argv)

    labels = [label.strip() for label in args.labels.split(",") if label.strip()] if args.labels else None
    comparisons = summarize_many(args.baseline, args.candidate, labels)

    if args.json_output:
        if len(comparisons) == 1:
            print(json.dumps(comparisons[0]["summary"], indent=2))
        else:
            print(json.dumps(comparisons, indent=2))
        return

    if len(comparisons) == 1:
        print_text_summary(comparisons[0]["summary"])
        return

    print_many_summary(comparisons)


if __name__ == "__main__":
    main()
