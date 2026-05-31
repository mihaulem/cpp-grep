import json
import subprocess
import time
from pathlib import Path


def benchmark_root(script_file: str) -> Path:
    return Path(script_file).resolve().parent.parent


def default_data_root(script_file: str) -> Path:
    return benchmark_root(script_file) / "data"


def load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def ensure_dir(path: Path) -> None:
    path.mkdir(parents=True, exist_ok=True)


def run_command(cmd: list[str], env: dict[str, str] | None = None) -> tuple[str, float]:
    start = time.perf_counter()
    proc = subprocess.run(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        env=env,
    )
    elapsed = time.perf_counter() - start

    if proc.returncode != 0:
        raise RuntimeError(
            f"Command failed ({proc.returncode})\nSTDOUT:\n{proc.stdout}\nSTDERR:\n{proc.stderr}"
        )

    return proc.stdout, elapsed


def parse_found_count(output: str) -> int:
    return parse_summary_output(output)["found_matches"]


def parse_summary_output(output: str) -> dict[str, int]:
    summary = {
        "found_matches": None,
        "scan_time_ms": None,
        "search_time_ms": None,
        "result_write_time_ms": None,
        "log_write_time_ms": None,
    }

    for line in output.splitlines():
        if line.startswith("Patterns count:"):
            summary["found_matches"] = int(line.split(":", maxsplit=1)[1].strip())
        elif line.startswith("Scan time:"):
            summary["scan_time_ms"] = int(line.split(":", maxsplit=1)[1].split()[0])
        elif line.startswith("Search time:"):
            summary["search_time_ms"] = int(line.split(":", maxsplit=1)[1].split()[0])
        elif line.startswith("Result write time:"):
            summary["result_write_time_ms"] = int(line.split(":", maxsplit=1)[1].split()[0])
        elif line.startswith("Log write time:"):
            summary["log_write_time_ms"] = int(line.split(":", maxsplit=1)[1].split()[0])

    missing = [key for key, value in summary.items() if value is None]
    if missing:
        raise ValueError(f"Missing summary fields in output: {', '.join(missing)}")

    return summary
