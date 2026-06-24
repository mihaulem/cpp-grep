import json
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPTS_DIR = Path(__file__).resolve().parents[1] / "scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

import generate_data  # noqa: E402
from common import count_non_overlapping  # noqa: E402


class GenerateDataTests(unittest.TestCase):
    def write_config(self, root: Path, payload: dict) -> Path:
        config_path = root / "config.json"
        config_path.write_text(json.dumps(payload), encoding="utf-8")
        return config_path

    def test_main_generates_suite_manifest_and_normalized_totals(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            data_root = tmp_path / "data"
            config_path = self.write_config(
                tmp_path,
                {
                    "needle": "aba",
                    "seed": 7,
                    "suites": {
                        "regime_based": {
                            "type": "regime_based",
                            "scenarios": {
                                "small_files": {
                                    "files": 4,
                                    "min_size": 24,
                                    "max_size": 32,
                                    "line_length": 8,
                                    "needles_per_file": 1,
                                }
                            },
                        },
                        "normalized": {
                            "type": "normalized",
                            "total_size_bytes": 120,
                            "total_matches": 12,
                            "scenarios": {
                                "many_small_files": {"files": 6, "line_length": 8},
                                "few_large_files": {"files": 3, "line_length": 16},
                            },
                        },
                    },
                },
            )

            generate_data.main(config_path, clean=True, data_root=data_root)

            manifest = json.loads((data_root / "expected.json").read_text(encoding="utf-8"))

            self.assertIn("suites", manifest)
            self.assertTrue((data_root / "regime_based" / "small_files").is_dir())
            self.assertTrue((data_root / "normalized" / "many_small_files").is_dir())
            self.assertTrue((data_root / "normalized" / "few_large_files").is_dir())

            many_small = manifest["suites"]["normalized"]["many_small_files"]["summary"]
            few_large = manifest["suites"]["normalized"]["few_large_files"]["summary"]

            self.assertEqual(many_small["total_bytes"], 120)
            self.assertEqual(few_large["total_bytes"], 120)
            self.assertEqual(many_small["expected_matches"], 12)
            self.assertEqual(few_large["expected_matches"], 12)

    def test_normalized_suite_can_generate_zero_match_files_without_accidental_hits(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            data_root = tmp_path / "data"
            config_path = self.write_config(
                tmp_path,
                {
                    "needle": "aa",
                    "seed": 11,
                    "suites": {
                        "normalized": {
                            "type": "normalized",
                            "total_size_bytes": 96,
                            "total_matches": 0,
                            "scenarios": {
                                "many_small_files": {"files": 4, "line_length": 8},
                                "few_large_files": {"files": 2, "line_length": 12},
                            },
                        }
                    },
                },
            )

            generate_data.main(config_path, clean=True, data_root=data_root)

            manifest = json.loads((data_root / "expected.json").read_text(encoding="utf-8"))
            for scenario_name, scenario_data in manifest["suites"]["normalized"].items():
                scenario_dir = data_root / "normalized" / scenario_name
                actual_total = 0
                for file_name, expected_matches in scenario_data["files"].items():
                    contents = (scenario_dir / file_name).read_text(encoding="utf-8")
                    self.assertEqual(expected_matches, 0)
                    self.assertEqual(count_non_overlapping(contents, "aa"), 0)
                    actual_total += len(contents.encode("utf-8"))

                self.assertEqual(actual_total, scenario_data["summary"]["total_bytes"])

    def test_normalized_suite_hits_exact_total_bytes_on_line_boundaries(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            data_root = tmp_path / "data"
            config_path = self.write_config(
                tmp_path,
                {
                    "needle": "aba",
                    "seed": 3,
                    "suites": {
                        "normalized": {
                            "type": "normalized",
                            "total_size_bytes": 36,
                            "total_matches": 2,
                            "scenarios": {
                                "boundary_case": {"files": 2, "line_length": 8}
                            },
                        }
                    },
                },
            )

            generate_data.main(config_path, clean=True, data_root=data_root)

            manifest = json.loads((data_root / "expected.json").read_text(encoding="utf-8"))
            summary = manifest["suites"]["normalized"]["boundary_case"]["summary"]
            self.assertEqual(summary["total_bytes"], 36)

    def test_tree_aware_layout_scatters_files_into_subdirectories(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            data_root = tmp_path / "data"
            config_path = self.write_config(
                tmp_path,
                {
                    "needle": "aba",
                    "seed": 13,
                    "suites": {
                        "normalized_tree": {
                            "type": "normalized",
                            "total_size_bytes": 120,
                            "total_matches": 12,
                            "scenarios": {
                                "depth2": {
                                    "files": 24,
                                    "line_length": 8,
                                    "tree_depth": 2,
                                    "files_per_leaf": 1,
                                },
                                "depth4": {
                                    "files": 24,
                                    "line_length": 8,
                                    "tree_depth": 4,
                                    "files_per_leaf": 1,
                                },
                            },
                        }
                    },
                },
            )

            generate_data.main(config_path, clean=True, data_root=data_root)

            manifest = json.loads((data_root / "expected.json").read_text(encoding="utf-8"))
            self.assertIn("normalized_tree", manifest["suites"])

            for scenario_name in ("depth2", "depth4"):
                scenario_dir = data_root / "normalized_tree" / scenario_name
                scenario_data = manifest["suites"]["normalized_tree"][scenario_name]
                self.assertEqual(scenario_data["summary"]["total_files"], 24)
                self.assertEqual(scenario_data["summary"]["expected_matches"], 12)

                for file_path_str, expected_matches in scenario_data["files"].items():
                    self.assertIn("/", file_path_str)
                    file_path = scenario_dir / file_path_str
                    self.assertTrue(file_path.is_file())
                    contents = file_path.read_text(encoding="utf-8")
                    self.assertEqual(count_non_overlapping(contents, "aba"), expected_matches)


if __name__ == "__main__":
    unittest.main()
