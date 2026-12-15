"""Sparse paired evaluation must never treat an omitted disagreement as a tie."""

import unittest
from copy import deepcopy

import flow_contrast
import numpy as np
import survive_predict as sp


class Replication(unittest.TestCase):
    def setUp(self):
        self.cases = ["0", "1"]
        self.choices = {
            "direct": np.array([sp.H, 0]),
            "svd1541": np.array([sp.H, 1]),
            "raw1541": np.array([sp.H, 0]),
        }
        self.early = np.ones((2, sp.H))
        self.rows = [
            {
                "case": "1",
                "candidate_id": sp.IDS[i],
                "ok": 1,
                "complete": 1,
                "jobs": 4,
                "prefix": 51,
                "action": 50,
                "arrival": 49,
                "search1": 47,
                "search2": 46,
                "search3": 45,
                "search4": 43 - i,
                "upper": 43 - i,
                "literal": 43 - i,
                "gap": 3 - i,
                "floor": 40,
                "prefix_sha": "A",
                "work": 50 + i,
            }
            for i in range(2)
        ]

    def grade(self, rows):
        return flow_contrast.contrasts(self.cases, self.choices, self.early, rows)

    def test_exact_agreement_is_zero(self):
        pairs, ledger = self.grade(self.rows)
        self.assertEqual(len(ledger), 6)
        self.assertEqual([r["literal"] for r in pairs], [1, 0, 1])
        self.assertEqual([r["work"] for r in pairs], [-1, 0, -1])
        self.assertEqual(ledger[0]["literal"], 0)

    def test_incomplete_or_duplicate_coverage(self):
        for rows in [self.rows[:1], self.rows * 2]:
            with self.assertRaises(ValueError):
                self.grade(rows)

    def test_changed_branch(self):
        for k, v in [
            ("jobs", 3),
            ("prefix_sha", "B"),
            ("upper", 2),
            ("action", 49),
            ("ok", 0),
        ]:
            rows = deepcopy(self.rows)
            rows[1][k] = v
            with self.assertRaises(ValueError):
                self.grade(rows)


if __name__ == "__main__":
    unittest.main()
