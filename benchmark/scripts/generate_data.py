import argparse
import json
import random
import shutil
import string
from pathlib import Path

from common import default_data_root, ensure_dir, load_json


BENCHMARK_DATA_ROOT = default_data_root(__file__)
DEFAULT_CONFIG_PATH = Path(__file__).resolve().parent.parent / "scenarios" / "default.json"


def count_non_overlapping(text: str, needle: str) -> int:
    count = 0
    start = 0
    while True:
        pos = text.find(needle, start)
        if pos == -1:
            return count
        count += 1
        start = pos + len(needle)


def choose_fill_char(needle: str) -> str:
    for candidate in string.ascii_lowercase + string.digits + "_-":
        if candidate != needle[:1]:
            return candidate
    raise ValueError("Could not choose safe filler character")


def build_line(line_length: int, needle: str, matches: int, fill_char: str) -> str:
    if line_length <= 0:
        return ""

    if matches == 0:
        return fill_char * line_length

    required = matches * len(needle)
    if required > line_length:
        raise ValueError("line too short for requested match count")

    line = needle * matches
    return line + (fill_char * (line_length - len(line)))


def split_line_lengths(size_bytes: int, line_length: int) -> list[int]:
    if size_bytes < 0:
        raise ValueError("size_bytes must be >= 0")
    if size_bytes == 0:
        return []
    if line_length <= 0:
        raise ValueError("line_length must be > 0")

    full_lines, remainder = divmod(size_bytes, line_length + 1)
    lengths = [line_length] * full_lines
    if remainder > 0:
        lengths.append(remainder)
    elif lengths:
        # Preserve exact byte targets when the file ends with a trailing newline.
        # Joining [..., ""] with "\n" adds one final newline byte without payload.
        lengths.append(0)
    return lengths


def assign_matches_to_lines(line_lengths: list[int], needle: str, total_matches: int) -> list[int]:
    if total_matches < 0:
        raise ValueError("total_matches must be >= 0")
    if total_matches == 0:
        return [0] * len(line_lengths)

    capacities = [line_length // len(needle) for line_length in line_lengths]
    if sum(capacities) < total_matches:
        raise ValueError("file too small for requested matches")

    assigned = [0] * len(line_lengths)
    remaining = total_matches
    idx = 0
    while remaining > 0:
        if capacities[idx] > assigned[idx]:
            assigned[idx] += 1
            remaining -= 1
        idx = (idx + 1) % len(line_lengths)
    return assigned


def build_file_contents(size_bytes: int, needle: str, total_matches: int, line_length: int) -> str:
    if total_matches > 0 and not needle:
        raise ValueError("needle must not be empty when matches > 0")

    fill_char = choose_fill_char(needle or "_")
    line_lengths = split_line_lengths(size_bytes, line_length)
    if not line_lengths:
        return ""

    matches_by_line = assign_matches_to_lines(line_lengths, needle, total_matches) if needle else [0] * len(line_lengths)
    lines = [
        build_line(current_length, needle, current_matches, fill_char)
        for current_length, current_matches in zip(line_lengths, matches_by_line)
    ]
    return "\n".join(lines)


def write_benchmark_file(path: Path, size_bytes: int, needle: str, total_matches: int, line_length: int) -> int:
    contents = build_file_contents(size_bytes, needle, total_matches, line_length)
    path.write_text(contents, encoding="utf-8")
    actual_matches = count_non_overlapping(contents, needle) if needle else 0
    if actual_matches != total_matches:
        raise AssertionError(
            f"generated file {path} mismatch: expected {total_matches} matches, got {actual_matches}"
        )
    return actual_matches


def distribute_total(total: int, buckets: int, minimums: list[int] | None = None) -> list[int]:
    if buckets <= 0:
        raise ValueError("buckets must be > 0")

    mins = minimums or [0] * buckets
    if len(mins) != buckets:
        raise ValueError("minimums length mismatch")

    remaining = total - sum(mins)
    if remaining < 0:
        raise ValueError("total smaller than minimum requirements")

    values = list(mins)
    base, extra = divmod(remaining, buckets)
    for index in range(buckets):
        values[index] += base + (1 if index < extra else 0)
    return values


def build_scenario_manifest(
    scenario_dir: Path,
    scenario_name: str,
    file_sizes: list[int],
    matches_per_file: list[int],
    line_length: int,
    needle: str,
) -> dict:
    expected_files: dict[str, int] = {}
    total_bytes = 0
    expected_matches = 0

    for file_index, (file_size, matches_for_file) in enumerate(zip(file_sizes, matches_per_file)):
        file_path = scenario_dir / f"{scenario_name}_{file_index}.txt"
        matches = write_benchmark_file(
            file_path,
            file_size,
            needle,
            matches_for_file,
            line_length,
        )
        expected_files[file_path.name] = matches
        total_bytes += file_path.stat().st_size
        expected_matches += matches

    return {
        "files": expected_files,
        "summary": {
            "total_files": len(file_sizes),
            "total_bytes": total_bytes,
            "expected_matches": expected_matches,
        },
    }


def generate_regime_scenario(
    scenario_dir: Path,
    scenario_name: str,
    scenario_config: dict,
    needle: str,
    rng: random.Random,
) -> dict:
    file_count = scenario_config["files"]
    file_sizes = [
        rng.randint(scenario_config["min_size"], scenario_config["max_size"])
        for _ in range(file_count)
    ]
    matches_per_file = [scenario_config.get("needles_per_file", 0)] * file_count
    return build_scenario_manifest(
        scenario_dir,
        scenario_name,
        file_sizes,
        matches_per_file,
        scenario_config["line_length"],
        needle,
    )


def generate_normalized_scenario(
    scenario_dir: Path,
    scenario_name: str,
    scenario_config: dict,
    suite_config: dict,
    needle: str,
) -> dict:
    file_count = scenario_config["files"]
    total_matches_target = suite_config["total_matches"]
    matches_per_file = distribute_total(total_matches_target, file_count)
    minimum_sizes = [max(1, match_count * max(1, len(needle))) for match_count in matches_per_file]
    file_sizes = distribute_total(suite_config["total_size_bytes"], file_count, minimum_sizes)
    return build_scenario_manifest(
        scenario_dir,
        scenario_name,
        file_sizes,
        matches_per_file,
        scenario_config["line_length"],
        needle,
    )


def generate_suite(
    suite_root: Path,
    suite_name: str,
    suite_config: dict,
    needle: str,
    rng: random.Random,
) -> dict:
    suite_manifest: dict[str, dict] = {}
    suite_type = suite_config.get("type", suite_name)

    for scenario_name, scenario_config in suite_config["scenarios"].items():
        scenario_dir = suite_root / scenario_name
        ensure_dir(scenario_dir)

        if suite_type == "normalized":
            suite_manifest[scenario_name] = generate_normalized_scenario(
                scenario_dir,
                scenario_name,
                scenario_config,
                suite_config,
                needle,
            )
        else:
            suite_manifest[scenario_name] = generate_regime_scenario(
                scenario_dir,
                scenario_name,
                scenario_config,
                needle,
                rng,
            )

    return suite_manifest


def main(config_path: Path, clean: bool = True, data_root: Path | None = None) -> None:
    config = load_json(config_path)
    rng = random.Random(config["seed"])

    data_root = data_root or BENCHMARK_DATA_ROOT
    ensure_dir(data_root)

    manifest = {"needle": config["needle"], "suites": {}}
    for suite_name, suite_config in config["suites"].items():
        suite_root = data_root / suite_name
        if clean and suite_root.exists():
            shutil.rmtree(suite_root)
        ensure_dir(suite_root)

        manifest["suites"][suite_name] = generate_suite(
            suite_root,
            suite_name,
            suite_config,
            config["needle"],
            rng,
        )

        scenario_count = len(suite_config["scenarios"])
        print(f"Generated suite '{suite_name}' with {scenario_count} scenarios.")

    with (data_root / "expected.json").open("w", encoding="utf-8") as output:
        json.dump(manifest, output, indent=2)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Generate cpp-grep benchmark datasets.")
    parser.add_argument("config", nargs="?", type=Path, default=DEFAULT_CONFIG_PATH)
    parser.add_argument(
        "--keep-existing",
        action="store_true",
        help="Do not clean suite directories before generation.",
    )
    args = parser.parse_args()

    main(args.config, clean=not args.keep_existing)
