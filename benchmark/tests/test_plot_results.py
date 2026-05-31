import csv
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPTS_DIR = Path(__file__).resolve().parents[1] / "scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

import plot_results  # noqa: E402


class PlotResultsTests(unittest.TestCase):
    def write_results_csv(self, path: Path) -> None:
        rows = []
        suites = {
            "regime_based": ["small_files", "large_files"],
            "normalized": ["many_small_files", "few_large_files"],
        }
        modes = ["search-only", "result-only", "full-cli"]
        threads = [1, 2]

        for suite_name, scenarios in suites.items():
            for scenario_name in scenarios:
                for mode in modes:
                    for thread_count in threads:
                        rows.append(
                            {
                                "suite": suite_name,
                                "scenario": scenario_name,
                                "mode": mode,
                                "iteration": 1,
                                "threads": thread_count,
                                "files": 10,
                                "expected_matches": 5,
                                "found_matches": 5,
                                "time_sec": float(thread_count + len(mode) + len(scenario_name)) / 10.0,
                            }
                        )

        with path.open("w", encoding="utf-8", newline="") as csv_file:
            writer = csv.DictWriter(
                csv_file,
                fieldnames=[
                    "suite",
                    "scenario",
                    "mode",
                    "iteration",
                    "threads",
                    "files",
                    "expected_matches",
                    "found_matches",
                    "time_sec",
                ],
            )
            writer.writeheader()
            writer.writerows(rows)

    def test_main_creates_balanced_slim_plot_set_per_suite(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            csv_path = tmp_path / "raw_results.csv"
            output_dir = tmp_path / "plots"
            self.write_results_csv(csv_path)

            plot_results.main(csv_path=csv_path, output_dir=output_dir)

            expected_files = [
                output_dir / "regime_based" / "time_by_mode_small_files.svg",
                output_dir / "regime_based" / "time_by_mode_large_files.svg",
                output_dir / "regime_based" / "time_by_scenario_search-only.svg",
                output_dir / "regime_based" / "time_by_scenario_result-only.svg",
                output_dir / "regime_based" / "time_by_scenario_full-cli.svg",
                output_dir / "regime_based" / "speedup_overview.svg",
                output_dir / "normalized" / "time_by_mode_many_small_files.svg",
                output_dir / "normalized" / "time_by_mode_few_large_files.svg",
                output_dir / "normalized" / "time_by_scenario_search-only.svg",
                output_dir / "normalized" / "time_by_scenario_result-only.svg",
                output_dir / "normalized" / "time_by_scenario_full-cli.svg",
                output_dir / "normalized" / "speedup_overview.svg",
            ]

            for file_path in expected_files:
                self.assertTrue(file_path.is_file(), file_path)


if __name__ == "__main__":
    unittest.main()
