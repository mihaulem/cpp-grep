#!/usr/bin/env python3

import csv
import math
import statistics
from collections import defaultdict
from pathlib import Path

from common import benchmark_root


BENCHMARK_ROOT = benchmark_root(__file__)
CSV_PATH = BENCHMARK_ROOT / "results" / "raw_results.csv"
OUTPUT_DIR = BENCHMARK_ROOT / "plots"

COLORS = [
    "#1f77b4",
    "#d62728",
    "#2ca02c",
    "#ff7f0e",
    "#9467bd",
    "#8c564b",
    "#17becf",
    "#e377c2",
    "#7f7f7f",
]


def load_results(csv_path: Path) -> list[dict]:
    with csv_path.open("r", encoding="utf-8", newline="") as csv_file:
        rows = list(csv.DictReader(csv_file))

    parsed = []
    for row in rows:
        parsed.append(
            {
                "suite": row["suite"],
                "scenario": row["scenario"],
                "mode": row["mode"],
                "iteration": int(row["iteration"]),
                "threads": int(row["threads"]),
                "files": int(row["files"]),
                "expected_matches": int(row["expected_matches"]),
                "found_matches": int(row["found_matches"]),
                "time_sec": float(row["time_sec"]),
            }
        )
    return parsed


def aggregate_results(rows: list[dict]) -> list[dict]:
    grouped: dict[tuple[str, str, str, int], list[float]] = defaultdict(list)
    for row in rows:
        key = (row["suite"], row["scenario"], row["mode"], row["threads"])
        grouped[key].append(row["time_sec"])

    aggregated = []
    for (suite, scenario, mode, threads), values in sorted(grouped.items()):
        aggregated.append(
            {
                "suite": suite,
                "scenario": scenario,
                "mode": mode,
                "threads": threads,
                "median_time": statistics.median(values),
            }
        )
    return aggregated


def group_series(entries: list[dict], key_name: str) -> dict[str, list[tuple[int, float]]]:
    grouped: dict[str, list[tuple[int, float]]] = defaultdict(list)
    for entry in entries:
        grouped[str(entry[key_name])].append((int(entry["threads"]), float(entry["median_time"])))
    for points in grouped.values():
        points.sort(key=lambda item: item[0])
    return dict(sorted(grouped.items()))


def compute_speedup_series(entries: list[dict]) -> dict[str, list[tuple[int, float]]]:
    grouped: dict[str, list[tuple[int, float]]] = defaultdict(list)
    base_times: dict[tuple[str, str], float] = {}

    for entry in entries:
        key = (entry["scenario"], entry["mode"])
        if entry["threads"] == 1:
            base_times[key] = entry["median_time"]

    for entry in entries:
        key = (entry["scenario"], entry["mode"])
        base_time = base_times.get(key)
        if base_time is None:
            continue
        label = f"{entry['scenario']} | {entry['mode']}"
        grouped[label].append((entry["threads"], base_time / entry["median_time"]))

    for points in grouped.values():
        points.sort(key=lambda item: item[0])
    return dict(sorted(grouped.items()))


def svg_escape(text: str) -> str:
    return (
        text.replace("&", "&amp;")
        .replace("<", "&lt;")
        .replace(">", "&gt;")
        .replace('"', "&quot;")
        .replace("'", "&apos;")
    )


def project_y(y_value: float, y_min: float, y_max: float, chart_top: float, chart_height: float) -> float:
    if math.isclose(y_max, y_min):
        return chart_top + chart_height / 2
    # SVG Y grows downward, so data values must be projected into the inverted
    # chart space after normalization.
    return chart_top + chart_height - ((y_value - y_min) / (y_max - y_min)) * chart_height


def build_polyline(
    points: list[tuple[int, float]],
    x_map: dict[int, float],
    y_min: float,
    y_max: float,
    chart_top: float,
    chart_height: float,
) -> str:
    coords = []
    for x_value, y_value in points:
        x = x_map[x_value]
        y = project_y(y_value, y_min, y_max, chart_top, chart_height)
        coords.append(f"{x:.1f},{y:.1f}")
    return " ".join(coords)


def write_line_chart_svg(
    path: Path,
    title: str,
    y_label: str,
    series: dict[str, list[tuple[int, float]]],
    include_ideal: bool = False,
) -> None:
    width = 980
    height = 620
    margin_left = 90
    margin_right = 260
    margin_top = 70
    margin_bottom = 80
    chart_width = width - margin_left - margin_right
    chart_height = height - margin_top - margin_bottom
    chart_left = margin_left
    chart_top = margin_top

    all_x = sorted({x for points in series.values() for x, _ in points})
    all_y = [y for points in series.values() for _, y in points]
    if include_ideal and all_x:
        all_y.extend(float(x) for x in all_x)

    y_min = 0.0
    y_max = max(all_y) if all_y else 1.0
    if y_max <= 0:
        y_max = 1.0
    if math.isclose(y_max, y_min):
        y_max = y_min + 1.0

    x_map = {}
    if len(all_x) == 1:
        x_map[all_x[0]] = chart_left + chart_width / 2
    else:
        for index, x_value in enumerate(all_x):
            x_map[x_value] = chart_left + (chart_width * index / (len(all_x) - 1))

    svg_parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">',
        '<rect width="100%" height="100%" fill="#f8f9fb" />',
        f'<text x="{chart_left}" y="36" font-size="24" font-family="monospace" fill="#1a1a1a">{svg_escape(title)}</text>',
        f'<line x1="{chart_left}" y1="{chart_top}" x2="{chart_left}" y2="{chart_top + chart_height}" stroke="#333" stroke-width="2" />',
        f'<line x1="{chart_left}" y1="{chart_top + chart_height}" x2="{chart_left + chart_width}" y2="{chart_top + chart_height}" stroke="#333" stroke-width="2" />',
    ]

    for tick_index in range(5):
        y_value = y_min + ((y_max - y_min) * tick_index / 4)
        y = chart_top + chart_height - (chart_height * tick_index / 4)
        svg_parts.append(
            f'<line x1="{chart_left}" y1="{y:.1f}" x2="{chart_left + chart_width}" y2="{y:.1f}" stroke="#d8dde6" stroke-width="1" />'
        )
        svg_parts.append(
            f'<text x="{chart_left - 12}" y="{y + 5:.1f}" text-anchor="end" font-size="12" font-family="monospace" fill="#444">{y_value:.2f}</text>'
        )

    for x_value in all_x:
        x = x_map[x_value]
        svg_parts.append(
            f'<line x1="{x:.1f}" y1="{chart_top}" x2="{x:.1f}" y2="{chart_top + chart_height}" stroke="#eef1f5" stroke-width="1" />'
        )
        svg_parts.append(
            f'<text x="{x:.1f}" y="{chart_top + chart_height + 24}" text-anchor="middle" font-size="12" font-family="monospace" fill="#444">{x_value}</text>'
        )

    svg_parts.append(
        f'<text x="{chart_left + chart_width / 2:.1f}" y="{height - 24}" text-anchor="middle" font-size="14" font-family="monospace" fill="#222">Threads</text>'
    )
    svg_parts.append(
        f'<text x="24" y="{chart_top + chart_height / 2:.1f}" transform="rotate(-90 24 {chart_top + chart_height / 2:.1f})" text-anchor="middle" font-size="14" font-family="monospace" fill="#222">{svg_escape(y_label)}</text>'
    )

    legend_y = chart_top + 18
    for index, (label, points) in enumerate(series.items()):
        color = COLORS[index % len(COLORS)]
        polyline = build_polyline(points, x_map, y_min, y_max, chart_top, chart_height)
        svg_parts.append(
            f'<polyline fill="none" stroke="{color}" stroke-width="3" points="{polyline}" />'
        )
        for x_value, y_value in points:
            x = x_map[x_value]
            y = project_y(y_value, y_min, y_max, chart_top, chart_height)
            svg_parts.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4" fill="{color}" />')

        legend_x = chart_left + chart_width + 24
        current_y = legend_y + (index * 22)
        svg_parts.append(
            f'<line x1="{legend_x}" y1="{current_y}" x2="{legend_x + 18}" y2="{current_y}" stroke="{color}" stroke-width="3" />'
        )
        svg_parts.append(
            f'<text x="{legend_x + 26}" y="{current_y + 4}" font-size="13" font-family="monospace" fill="#222">{svg_escape(label)}</text>'
        )

    if include_ideal and all_x:
        ideal_points = [(x_value, float(x_value)) for x_value in all_x]
        polyline = build_polyline(ideal_points, x_map, y_min, y_max, chart_top, chart_height)
        svg_parts.append(
            f'<polyline fill="none" stroke="#111" stroke-dasharray="8 6" stroke-width="2" points="{polyline}" />'
        )
        svg_parts.append(
            f'<text x="{chart_left + chart_width + 24}" y="{legend_y + (len(series) * 22) + 4}" font-size="13" font-family="monospace" fill="#222">Ideal scaling</text>'
        )

    svg_parts.append("</svg>")
    path.write_text("\n".join(svg_parts), encoding="utf-8")


def write_suite_plots(suite_name: str, suite_entries: list[dict], output_dir: Path) -> None:
    suite_dir = output_dir / suite_name
    suite_dir.mkdir(parents=True, exist_ok=True)

    scenarios = sorted({entry["scenario"] for entry in suite_entries})
    modes = sorted({entry["mode"] for entry in suite_entries})

    for scenario_name in scenarios:
        scenario_entries = [entry for entry in suite_entries if entry["scenario"] == scenario_name]
        series = group_series(scenario_entries, "mode")
        write_line_chart_svg(
            suite_dir / f"time_by_mode_{scenario_name}.svg",
            f"{suite_name}: time vs threads by mode ({scenario_name})",
            "Median time [s]",
            series,
        )

    for mode_name in modes:
        mode_entries = [entry for entry in suite_entries if entry["mode"] == mode_name]
        series = group_series(mode_entries, "scenario")
        write_line_chart_svg(
            suite_dir / f"time_by_scenario_{mode_name}.svg",
            f"{suite_name}: time vs threads by scenario ({mode_name})",
            "Median time [s]",
            series,
        )

    speedup_series = compute_speedup_series(suite_entries)
    write_line_chart_svg(
        suite_dir / "speedup_overview.svg",
        f"{suite_name}: speedup overview",
        "Speedup",
        speedup_series,
        include_ideal=True,
    )


def main(csv_path: Path = CSV_PATH, output_dir: Path = OUTPUT_DIR) -> None:
    rows = load_results(csv_path)
    aggregated = aggregate_results(rows)

    suites = sorted({entry["suite"] for entry in aggregated})
    for suite_name in suites:
        suite_entries = [entry for entry in aggregated if entry["suite"] == suite_name]
        write_suite_plots(suite_name, suite_entries, output_dir)

    print(f"Plots saved to: {output_dir.resolve()}")


if __name__ == "__main__":
    main()
