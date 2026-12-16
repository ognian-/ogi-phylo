"""Regression cases for validation work envelopes and per-path limits."""

import unittest

from shift_confirm_grade import checkpoint, contrast
from shift_confirm_run import limits


class ConfirmationTest(unittest.TestCase):
    def test_charged_prefix(self):
        spec = {"acquisition_work": "10", "work": "8", "job4": "220"}
        row = {
            "arrival": "211",
            "rounds": "1",
            "work0": "6",
            "jobs0": "0",
            "search0": "211",
            "work1": "18",
            "jobs1": "2",
            "search1": "201",
        }
        self.assertEqual(checkpoint(spec, row, 9), (None, 0, 0, "unavailable"))
        self.assertEqual(checkpoint(spec, row, 17), (220, 0, 10, "hold"))
        self.assertEqual(checkpoint(spec, row, 18), (211, 0, 18, "wide"))
        self.assertEqual(checkpoint(spec, row, 35), (211, 0, 24, "bootstrap"))
        self.assertEqual(checkpoint(spec, row, 36), (201, 2, 36, "search"))

    def test_cap_includes_verified_stops(self):
        jobs = [
            {"kind": "paths", "stop": "work_cap", "verified": True, "work": 100},
            {"kind": "paid", "work": 1000},
            {"kind": "paths", "stop": "repair_work_cap", "verified": False, "work": 90},
        ]
        receipt = {"paths": 2, "paths_work": 190}
        summary = limits(jobs, 100, receipt)
        self.assertEqual(summary["work_stops"], 2)
        self.assertEqual(summary["verified_at_limit"], 1)
        self.assertEqual(summary["peak_path_work"], 100)
        with self.assertRaises(ValueError):
            limits(jobs, 99, receipt)

    def test_matched_interval(self):
        self.assertEqual(contrast([5] * 64)["lo"], 5)
        self.assertEqual(contrast([5] * 64)["hi"], 5)
        self.assertEqual(contrast([0, 5, -2])["saving"], 3)


if __name__ == "__main__":
    unittest.main()
