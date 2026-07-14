import csv
import json
import os
import stat
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPTS_DIR = Path(__file__).resolve().parents[1] / "scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

import run_benchmarks  # noqa: E402


class RunBenchmarksTests(unittest.TestCase):
    def write_config(self, root: Path) -> Path:
        config = {
            "needle": "aba",
            "seed": 5,
            "suites": {
                "regime_based": {
                    "type": "regime_based",
                    "scenarios": {
                        "small_files": {
                            "files": 1,
                            "min_size": 16,
                            "max_size": 16,
                            "line_length": 8,
                            "needles_per_file": 0,
                        }
                    },
                },
                "normalized": {
                    "type": "normalized",
                    "total_size_bytes": 16,
                    "total_matches": 0,
                    "scenarios": {
                        "few_large_files": {
                            "files": 1,
                            "line_length": 8,
                        }
                    },
                },
            },
        }
        path = root / "config.json"
        path.write_text(json.dumps(config), encoding="utf-8")
        return path

    def write_manifest_and_data(self, data_root: Path) -> None:
        layout = {
            "regime_based": ["small_files"],
            "normalized": ["few_large_files"],
        }
        manifest = {"needle": "aba", "suites": {}}
        for suite_name, scenarios in layout.items():
            manifest["suites"][suite_name] = {}
            for scenario_name in scenarios:
                scenario_dir = data_root / suite_name / scenario_name
                scenario_dir.mkdir(parents=True, exist_ok=True)
                file_name = f"{scenario_name}_0.txt"
                (scenario_dir / file_name).write_text("xxxxxxxx", encoding="utf-8")
                manifest["suites"][suite_name][scenario_name] = {
                    "files": {file_name: 0},
                    "summary": {
                        "total_files": 1,
                        "total_bytes": 8,
                        "expected_matches": 0,
                    },
                }

        (data_root / "expected.json").write_text(json.dumps(manifest), encoding="utf-8")

    def write_fake_binary(self, root: Path, run_log: Path) -> Path:
        script = root / "fake_cpp_grep.py"
        script.write_text(
            "\n".join(
                [
                    "#!/usr/bin/env python3",
                    "import json",
                    "import os",
                    "import sys",
                    "from pathlib import Path",
                    "",
                    "args = sys.argv[1:]",
                    "entry = {'args': args}",
                    "Path(os.environ['CPP_GREP_RUN_LOG']).open('a', encoding='utf-8').write(json.dumps(entry) + '\\n')",
                    "if '--result-file' in args:",
                    "    result_path = Path(args[args.index('--result-file') + 1])",
                    "    result_path.write_text('result\\n', encoding='utf-8')",
                    "if '--log-file' in args and '--no-log' not in args and '--no-output' not in args:",
                    "    log_path = Path(args[args.index('--log-file') + 1])",
                    "    log_path.write_text('log\\n', encoding='utf-8')",
                    "print('Patterns count:     0')",
                    "print('Scan time:          1 milliseconds')",
                    "print('Search time:        2 milliseconds')",
                    "print('Result write time:  3 milliseconds')",
                    "print('Log write time:     4 milliseconds')",
                ]
            ),
            encoding="utf-8",
        )
        script.chmod(script.stat().st_mode | stat.S_IEXEC)
        return script

    def test_build_run_plan_covers_full_cartesian_product(self) -> None:
        plan = run_benchmarks.build_run_plan(
            scenario_pairs=[("regime_based", "small_files"), ("normalized", "few_large_files")],
            modes=["search-only", "result-only", "full-cli"],
            threads=[1, 4],
            iterations=2,
            shuffle=True,
            seed=13,
        )

        self.assertEqual(len(plan), 24)
        self.assertEqual(
            {
                (entry["suite"], entry["scenario"], entry["mode"], entry["threads"], entry["iteration"])
                for entry in plan
            },
            {
                (suite, scenario, mode, threads, iteration)
                for suite, scenario in [("regime_based", "small_files"), ("normalized", "few_large_files")]
                for mode in ["search-only", "result-only", "full-cli"]
                for threads in [1, 4]
                for iteration in [1, 2]
            },
        )

    def test_main_writes_unified_csv_and_uses_fresh_output_files(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            data_root = tmp_path / "data"
            results_path = tmp_path / "raw_results.csv"
            run_log = tmp_path / "run_log.jsonl"
            config_path = self.write_config(tmp_path)
            self.write_manifest_and_data(data_root)
            binary_path = self.write_fake_binary(tmp_path, run_log)

            env = os.environ.copy()
            env["CPP_GREP_RUN_LOG"] = str(run_log)

            run_benchmarks.main(
                config_path=config_path,
                bin_path=binary_path,
                threads=[1, 2],
                iterations=2,
                warmups=0,
                shuffle_runs=False,
                data_root=data_root,
                results_path=results_path,
                env=env,
            )

            with results_path.open("r", encoding="utf-8", newline="") as csv_file:
                rows = list(csv.DictReader(csv_file))

            self.assertEqual(len(rows), 24)
            self.assertEqual(
                set(rows[0].keys()),
                {
                    "suite",
                    "scenario",
                    "mode",
                    "iteration",
                    "threads",
                    "files",
                    "expected_matches",
                    "found_matches",
                    "time_sec",
                    "scan_time_ms",
                    "search_time_ms",
                    "result_write_time_ms",
                    "log_write_time_ms",
                },
            )
            self.assertTrue(all(row["scan_time_ms"] == "1" for row in rows))
            self.assertTrue(all(row["search_time_ms"] == "2" for row in rows))
            self.assertTrue(all(row["result_write_time_ms"] == "3" for row in rows))
            self.assertTrue(all(row["log_write_time_ms"] == "4" for row in rows))

            logged_runs = [
                json.loads(line)
                for line in run_log.read_text(encoding="utf-8").splitlines()
                if line.strip()
            ]
            self.assertEqual(len(logged_runs), 24)

            result_paths = []
            log_paths = []
            for run in logged_runs:
                args = run["args"]
                if "--result-file" in args:
                    result_paths.append(args[args.index("--result-file") + 1])
                if "--log-file" in args and "--no-log" not in args and "--no-output" not in args:
                    log_paths.append(args[args.index("--log-file") + 1])

            # Default save_output=False → --no-output for all modes → no result/log files
            self.assertEqual(len(result_paths), 0)
            self.assertEqual(len(log_paths), 0)

    def test_main_save_output_creates_result_and_log_files(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            data_root = tmp_path / "data"
            results_path = tmp_path / "raw_results.csv"
            runs_root = tmp_path / "runs"
            run_log = tmp_path / "run_log.jsonl"
            config_path = self.write_config(tmp_path)
            self.write_manifest_and_data(data_root)
            binary_path = self.write_fake_binary(tmp_path, run_log)

            env = os.environ.copy()
            env["CPP_GREP_RUN_LOG"] = str(run_log)

            run_benchmarks.main(
                config_path=config_path,
                bin_path=binary_path,
                threads=[1, 2],
                iterations=2,
                warmups=0,
                shuffle_runs=False,
                data_root=data_root,
                results_path=results_path,
                runs_root=runs_root,
                env=env,
                save_output=True,
            )

            logged_runs = [
                json.loads(line)
                for line in run_log.read_text(encoding="utf-8").splitlines()
                if line.strip()
            ]
            self.assertEqual(len(logged_runs), 24)

            result_paths = []
            log_paths = []
            for run in logged_runs:
                args = run["args"]
                if "--result-file" in args:
                    result_paths.append(args[args.index("--result-file") + 1])
                if "--log-file" in args and "--no-log" not in args and "--no-output" not in args:
                    log_paths.append(args[args.index("--log-file") + 1])

            # save_output=True → result-only and full-cli modes write files
            self.assertEqual(len(result_paths), 16)
            self.assertEqual(len(result_paths), len(set(result_paths)))
            self.assertEqual(len(log_paths), 8)
            self.assertEqual(len(log_paths), len(set(log_paths)))


if __name__ == "__main__":
    unittest.main()
