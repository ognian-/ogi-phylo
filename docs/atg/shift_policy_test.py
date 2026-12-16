"""Small deterministic tests for scheduling, checkpoint charging and pairing."""

import unittest

from shift_policy_audit import check_clock, menu
from shift_policy_grade import contrast, paired, prefix


def job(name, generation):
    return {"kind": name[:-1], "depth": int(name[-1]), "generation": generation}


class ShiftTests(unittest.TestCase):
    def test_positions(self):
        for name, index in [("advance", 0), ("ordinary", 5), ("delay", 7)]:
            self.assertEqual(menu(name).index("paths3"), index)
        self.assertNotIn("paths3", menu("omit"))

    def test_clock_resets_only_on_generation_change(self):
        check_clock("advance", [job("paths3", 1), job("paths3", 2), job("pure0", 2)])
        check_clock("ordinary", [job(k, 1) for k in menu("ordinary")[:6]])
        with self.assertRaises(ValueError):
            check_clock("advance", [job("paths3", 1), job("paths3", 1)])
        with self.assertRaises(ValueError):
            check_clock("omit", [job("paths3", 1)])

    def test_prefix_credit(self):
        row = {
            "arrival": "102",
            "rounds": "2",
            "search0": "102",
            "search1": "101",
            "search2": "87",
            "work0": "8",
            "work1": "18",
            "work2": "60",
            "jobs0": "0",
            "jobs1": "2",
            "jobs2": "4",
        }
        self.assertEqual(prefix(row, 7), (102, 0, 0))
        self.assertEqual(prefix(row, 8), (102, 0, 8))
        self.assertEqual(prefix(row, 17), (102, 0, 8))
        self.assertEqual(prefix(row, 59), (101, 2, 18))
        self.assertEqual(prefix(row, 60), (87, 4, 60))

    def test_pairing(self):
        rows = [
            {"seed": "t", "case": "x", "method": m, "arrival": "102"}
            for m in ("ordinary", "advance", "delay", "omit")
        ]
        self.assertEqual(len(paired(rows)), 1)
        with self.assertRaises(ValueError):
            paired(rows + rows[:1])
        with self.assertRaises(ValueError):
            paired(rows[:3])
        rows[-1]["arrival"] = "101"
        with self.assertRaises(ValueError):
            paired(rows)

    def test_founder_bootstrap(self):
        self.assertEqual(contrast([3] * 64)["lo"], 3)
        self.assertEqual(contrast([3] * 64)["hi"], 3)
        self.assertEqual(contrast([-1, 0, 2])["saving"], 1)
        self.assertEqual(contrast([]), {"n": 0})


if __name__ == "__main__":
    unittest.main()
