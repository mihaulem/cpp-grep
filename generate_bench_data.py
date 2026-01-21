#!/usr/bin/env python3

import random
import string
import json
from pathlib import Path

# -----------------------
# Configuration
# -----------------------

BASE_DIR = Path("bench_data")

SCENARIOS = {
    "small": {
        "files": 10_000,
        "min_size": 5 * 1024,       # 5 KB
        "max_size": 15 * 1024,      # 15 KB
        "line_length": 80,
        "needles_per_file": 1,
    },
    "medium": {
        "files": 1_000,
        "min_size": 100 * 1024,     # 100 KB
        "max_size": 5 * 1024 * 1024,# 5 MB
        "line_length": 160,
        "needles_per_file": 5,
    },
    "large": {
        "files": 100,
        "min_size": 10 * 1024 * 1024,  # 10 MB
        "max_size": 50 * 1024 * 1024,  # 50 MB
        "line_length": 320,
        "needles_per_file": 20,
    },
}

NEEDLE = "__CPP_GREP_NEEDLE__"
RANDOM_WORD_LEN = len(NEEDLE) + 2
SEED = 42

# -----------------------
# Helpers
# -----------------------

def random_word():
    return ''.join(random.choices(string.ascii_lowercase, k=RANDOM_WORD_LEN))

def generate_text(target_size: int, needles: int, line_length: int):
    words = []
    estimated_words = (target_size - len(NEEDLE) - 10) // (RANDOM_WORD_LEN + 1)

    line_num = 1
    for i in range(estimated_words):
        if (i*RANDOM_WORD_LEN)/line_num  > line_length:
            words.append(random_word().join("\n"))
            line_num += 1
        words.append(random_word())

    insert_positions = random.sample(range(len(words)), k=needles)

    for pos in insert_positions:
        words[pos] = NEEDLE

    text = " ".join(words)

    # Trim or pad to target size
    if len(text) > target_size:
        text = text[:target_size]
    else:
        text += " " * (target_size - len(text))

    return text, needles

# -----------------------
# Main
# -----------------------

def main():
    random.seed(SEED)
    BASE_DIR.mkdir(exist_ok=True)

    expected = {}

    for scenario, cfg in SCENARIOS.items():
        scenario_dir = BASE_DIR / scenario
        scenario_dir.mkdir(exist_ok=True)

        expected[scenario] = {}

        for i in range(cfg["files"]):
            size = random.randint(cfg["min_size"], cfg["max_size"])
            content, needle_count = generate_text(size, cfg["needles_per_file"], cfg["line_length"])

            file_path = scenario_dir / f"{scenario}_{i}.txt"
            with open(file_path, "w", encoding="utf-8") as f:
                f.write(content)

            expected[scenario][str(file_path)] = needle_count

         
        print(f"{scenario} scenario generated")

    with open(BASE_DIR / "expected.json", "w", encoding="utf-8") as f:
        json.dump(expected, f, indent=2)

    print("Benchmark data generation complete.")

if __name__ == "__main__":
    main()
