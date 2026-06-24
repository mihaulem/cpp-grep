import csv
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPTS_DIR = Path(__file__).resolve().parents[1] / "scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

import compare_results  # noqa: E402


class CompareResultsTests(unittest.TestCase):
    def write_csv(self, path: Path, rows: list[dict[str, str]], fieldnames: list[str] | None = None) -> None:
        fieldnames = fieldnames or [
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
        ]
        with path.open("w", encoding="utf-8", newline="") as handle:
            writer = csv.DictWriter(handle, fieldnames=fieldnames)
            writer.writeheader()
            writer.writerows(rows)

    def test_compare_json_reports_canonical_row_medians(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            baseline_path = tmp_path / "baseline.csv"
            candidate_path = tmp_path / "candidate.csv"

            self.write_csv(
                baseline_path,
                [
                    {
                        "suite": "regime_based",
                        "scenario": "small_files",
                        "mode": "search-only",
                        "iteration": "1",
                        "threads": "1",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.100",
                        "scan_time_ms": "40",
                        "search_time_ms": "55",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                    {
                        "suite": "regime_based",
                        "scenario": "small_files",
                        "mode": "search-only",
                        "iteration": "2",
                        "threads": "1",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.120",
                        "scan_time_ms": "42",
                        "search_time_ms": "58",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                    {
                        "suite": "regime_based",
                        "scenario": "small_files",
                        "mode": "search-only",
                        "iteration": "1",
                        "threads": "16",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.050",
                        "scan_time_ms": "39",
                        "search_time_ms": "8",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                    {
                        "suite": "regime_based",
                        "scenario": "small_files",
                        "mode": "search-only",
                        "iteration": "2",
                        "threads": "16",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.040",
                        "scan_time_ms": "41",
                        "search_time_ms": "7",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                    {
                        "suite": "normalized",
                        "scenario": "medium_files",
                        "mode": "result-only",
                        "iteration": "1",
                        "threads": "1",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "9.999",
                        "scan_time_ms": "1",
                        "search_time_ms": "1",
                        "result_write_time_ms": "1",
                        "log_write_time_ms": "1",
                    },
                ],
            )

            self.write_csv(
                candidate_path,
                [
                    {
                        "suite": "regime_based",
                        "scenario": "small_files",
                        "mode": "search-only",
                        "iteration": "1",
                        "threads": "1",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.080",
                        "scan_time_ms": "35",
                        "search_time_ms": "40",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                    {
                        "suite": "regime_based",
                        "scenario": "small_files",
                        "mode": "search-only",
                        "iteration": "2",
                        "threads": "1",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.090",
                        "scan_time_ms": "34",
                        "search_time_ms": "41",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                    {
                        "suite": "regime_based",
                        "scenario": "small_files",
                        "mode": "search-only",
                        "iteration": "1",
                        "threads": "16",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.030",
                        "scan_time_ms": "28",
                        "search_time_ms": "4",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                    {
                        "suite": "regime_based",
                        "scenario": "small_files",
                        "mode": "search-only",
                        "iteration": "2",
                        "threads": "16",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.040",
                        "scan_time_ms": "30",
                        "search_time_ms": "5",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                ],
            )

            captured = io.StringIO()
            old_stdout = sys.stdout
            sys.stdout = captured
            try:
                compare_results.main([str(baseline_path), str(candidate_path), "--json"])
            finally:
                sys.stdout = old_stdout

            summary = json.loads(captured.getvalue())
            self.assertEqual(len(summary), 1)

            row = summary[0]
            self.assertEqual(row["suite"], "regime_based")
            self.assertEqual(row["scenario"], "small_files")
            self.assertEqual(row["mode"], "search-only")
            self.assertAlmostEqual(row["baseline"]["time_1t_sec"], 0.11)
            self.assertAlmostEqual(row["candidate"]["time_1t_sec"], 0.085)
            self.assertAlmostEqual(row["baseline"]["time_16t_sec"], 0.045)
            self.assertAlmostEqual(row["candidate"]["time_16t_sec"], 0.035)
            self.assertAlmostEqual(row["baseline"]["speedup_16t"], 0.11 / 0.045)
            self.assertAlmostEqual(row["candidate"]["speedup_16t"], 0.085 / 0.035)
            self.assertAlmostEqual(row["delta"]["time_1t_pct"], ((0.085 - 0.11) / 0.11) * 100.0)
            self.assertAlmostEqual(row["delta"]["scan_1t_pct"], ((34.5 - 41.0) / 41.0) * 100.0)

    def test_compare_text_includes_readable_delta_summary(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            baseline_path = tmp_path / "baseline.csv"
            candidate_path = tmp_path / "candidate.csv"

            rows = [
                {
                    "suite": "normalized",
                    "scenario": "large_files",
                    "mode": "full-cli",
                    "iteration": "1",
                    "threads": "1",
                    "files": "10",
                    "expected_matches": "3",
                    "found_matches": "3",
                    "time_sec": "0.020",
                    "scan_time_ms": "3",
                    "search_time_ms": "10",
                    "result_write_time_ms": "4",
                    "log_write_time_ms": "2",
                },
                {
                    "suite": "normalized",
                    "scenario": "large_files",
                    "mode": "full-cli",
                    "iteration": "1",
                    "threads": "16",
                    "files": "10",
                    "expected_matches": "3",
                    "found_matches": "3",
                    "time_sec": "0.010",
                    "scan_time_ms": "3",
                    "search_time_ms": "3",
                    "result_write_time_ms": "2",
                    "log_write_time_ms": "1",
                },
            ]
            self.write_csv(baseline_path, rows)

            faster_rows = [dict(row) for row in rows]
            faster_rows[0]["time_sec"] = "0.018"
            faster_rows[1]["time_sec"] = "0.008"
            self.write_csv(candidate_path, faster_rows)

            captured = io.StringIO()
            old_stdout = sys.stdout
            sys.stdout = captured
            try:
                compare_results.main([str(baseline_path), str(candidate_path)])
            finally:
                sys.stdout = old_stdout

            output = captured.getvalue()
            self.assertIn("normalized/large_files/full-cli", output)
            self.assertIn("1T", output)
            self.assertIn("16T", output)
            self.assertIn("speedup", output)

    def test_compare_json_tolerates_baseline_without_phase_columns(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            baseline_path = tmp_path / "baseline.csv"
            candidate_path = tmp_path / "candidate.csv"

            baseline_rows = [
                {
                    "suite": "regime_based",
                    "scenario": "medium_files",
                    "mode": "search-only",
                    "iteration": "1",
                    "threads": "1",
                    "files": "10",
                    "expected_matches": "3",
                    "found_matches": "3",
                    "time_sec": "0.500",
                },
                {
                    "suite": "regime_based",
                    "scenario": "medium_files",
                    "mode": "search-only",
                    "iteration": "1",
                    "threads": "16",
                    "files": "10",
                    "expected_matches": "3",
                    "found_matches": "3",
                    "time_sec": "0.100",
                },
            ]
            self.write_csv(
                baseline_path,
                baseline_rows,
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

            self.write_csv(
                candidate_path,
                [
                    {
                        "suite": "regime_based",
                        "scenario": "medium_files",
                        "mode": "search-only",
                        "iteration": "1",
                        "threads": "1",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.450",
                        "scan_time_ms": "30",
                        "search_time_ms": "400",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                    {
                        "suite": "regime_based",
                        "scenario": "medium_files",
                        "mode": "search-only",
                        "iteration": "1",
                        "threads": "16",
                        "files": "10",
                        "expected_matches": "3",
                        "found_matches": "3",
                        "time_sec": "0.090",
                        "scan_time_ms": "31",
                        "search_time_ms": "55",
                        "result_write_time_ms": "0",
                        "log_write_time_ms": "0",
                    },
                ],
            )

            captured = io.StringIO()
            old_stdout = sys.stdout
            sys.stdout = captured
            try:
                compare_results.main([str(baseline_path), str(candidate_path), "--json"])
            finally:
                sys.stdout = old_stdout

            summary = json.loads(captured.getvalue())
            self.assertEqual(len(summary), 1)
            row = summary[0]
            self.assertAlmostEqual(row["baseline"]["time_1t_sec"], 0.5)
            self.assertAlmostEqual(row["candidate"]["time_16t_sec"], 0.09)
            self.assertIsNone(row["baseline"]["scan_1t_ms"])
            self.assertIsNone(row["delta"]["scan_1t_pct"])

    def test_compare_accepts_multiple_candidates_with_labels(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            baseline_path = tmp_path / "baseline.csv"
            first_path = tmp_path / "first.csv"
            second_path = tmp_path / "second.csv"

            rows = [
                {
                    "suite": "regime_based",
                    "scenario": "small_files",
                    "mode": "search-only",
                    "iteration": "1",
                    "threads": "1",
                    "files": "10",
                    "expected_matches": "3",
                    "found_matches": "3",
                    "time_sec": "0.100",
                    "scan_time_ms": "30",
                    "search_time_ms": "60",
                    "result_write_time_ms": "0",
                    "log_write_time_ms": "0",
                },
                {
                    "suite": "regime_based",
                    "scenario": "small_files",
                    "mode": "search-only",
                    "iteration": "1",
                    "threads": "16",
                    "files": "10",
                    "expected_matches": "3",
                    "found_matches": "3",
                    "time_sec": "0.050",
                    "scan_time_ms": "30",
                    "search_time_ms": "15",
                    "result_write_time_ms": "0",
                    "log_write_time_ms": "0",
                },
            ]
            self.write_csv(baseline_path, rows)

            first_rows = [dict(row) for row in rows]
            first_rows[0]["time_sec"] = "0.090"
            first_rows[1]["time_sec"] = "0.045"
            self.write_csv(first_path, first_rows)

            second_rows = [dict(row) for row in rows]
            second_rows[0]["time_sec"] = "0.080"
            second_rows[1]["time_sec"] = "0.040"
            self.write_csv(second_path, second_rows)

            captured = io.StringIO()
            old_stdout = sys.stdout
            sys.stdout = captured
            try:
                compare_results.main(
                    [
                        str(baseline_path),
                        str(first_path),
                        str(second_path),
                        "--labels",
                        "first,second",
                    ]
                )
            finally:
                sys.stdout = old_stdout

            output = captured.getvalue()
            self.assertIn("## first", output)
            self.assertIn("## second", output)
            self.assertIn("## 16T Progression", output)
            self.assertIn("regime_based/small_files/search-only", output)


if __name__ == "__main__":
    unittest.main()
