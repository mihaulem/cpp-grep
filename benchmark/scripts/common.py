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
    for line in output.splitlines():
        if line.startswith("Patterns count:"):
            return int(line.split(":")[1].strip())
    raise ValueError("Patterns count not found in output")
