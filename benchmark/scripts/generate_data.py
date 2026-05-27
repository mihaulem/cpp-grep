import random
import string
from pathlib import Path
import json
import sys

from common import load_json, ensure_dir


def random_word(length: int) -> str:
    return "".join(random.choices(string.ascii_lowercase, k=length))

def generate_file(
    path: Path,
    size_bytes: int,
    needle: str,
    needles_per_file: int,
    line_length: int,
) -> int:
    needle_len = len(needle)

    approx_lines = max(1, size_bytes // (line_length + 1))

    if needles_per_file <= 0:
        raise ValueError("needles_per_file must be > 0")
    insert_every = max(1, approx_lines // needles_per_file)
    matches = 0

    lines: list[str] = []

    for i in range(approx_lines):
        if matches < needles_per_file and i % insert_every == 0:
            # needle inside line
            padding = max(0, line_length - needle_len)
            left = random_word(padding // 2)
            right = random_word(padding - len(left))
            line = left + needle + right
            matches += 1
        else:
            line = random_word(line_length)

        lines.append(line)

    path.write_text("\n".join(lines), encoding="utf-8")
    return matches



def main(config_path: Path) -> None:
    cfg = load_json(config_path)
    random.seed(cfg["seed"])

    data_root = Path(__file__).parent.parent / "data"
    ensure_dir(data_root)

    expected = {}

    for name, sc in cfg["scenarios"].items():
        scenario_dir = data_root / name
        ensure_dir(scenario_dir)

        expected[name] = {}

        for i in range(sc["files"]):
            size = random.randint(sc["min_size"], sc["max_size"])
            file_path = scenario_dir / f"{name}_{i}.txt"

            matches = generate_file(
                file_path,
                size,
                cfg["needle"],
                sc["needles_per_file"],
                sc["line_length"],
            )

            expected[name][str(file_path)] = matches
        print(f"Generated scenario '{name}' with {sc['files']} files of size [{sc['min_size']//1024}, {sc['max_size']//1024}] kbytes.")
        
    with open(data_root / "expected.json", "w", encoding="utf-8") as f:
        json.dump(expected, f, indent=2)


if __name__ == "__main__":
    default_config = Path(__file__).parent.parent / "scenarios/default.json"
    if len(sys.argv) == 1:
        main(default_config)
    elif len(sys.argv) == 2:
        main(Path(sys.argv[1]))
    else:
        print(f"Usage: generate_data.py <config.json> ({str(default_config)} by default)")
        sys.exit(1)
