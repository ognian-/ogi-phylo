"""Small checks for the estimand and the admission gate."""

import unittest
from unittest.mock import patch

import construct_panel_grade as grade


class FounderTests(unittest.TestCase):
    def test_best_witness_and_strongest_proof_can_have_different_owners(self):
        def arm(mode, score, floor):
            return {
                "mode": mode,
                "terminal": str(score + 1),
                "score": str(score),
                "floor": str(floor),
                "kind": "binary",
            }

        refs = [{"search2": "30", "score": "25", "floor": "20"}]
        arms = [
            arm(m, v, f) for m in grade.MODES["binary"] for v, f in ((23, 19), (24, 21))
        ]
        summary = grade.founder("case", refs, arms)
        self.assertEqual((summary["best"], summary["best_floor"]), (23, 21))
        self.assertEqual(summary["binary"], 2)
        self.assertEqual(summary["wide_donor"], 24)
        with self.assertRaises(ValueError):
            grade.founder("case", refs, [arm("wide", 19, 12)])

    def test_censored_proof_is_excluded_from_comparison(self):
        rows = [{"a": None, "b": 31}, {"a": 27, "b": 26}, {"a": 28, "b": None}]
        paired = grade.floors(rows, "a", "b")
        self.assertEqual(paired["paired"], 1)
        self.assertEqual(paired["b_minus_a"]["saving"], -1)
        self.assertEqual(paired["a_sum"], 27)
        self.assertEqual(paired["b_sum"], 26)
        unknown = grade.founder(
            "case", [{"search2": "30", "score": "29", "floor": ""}], []
        )
        self.assertIsNone(unknown["best_floor"])

    def test_equal_branches_keep_their_weight(self):
        result = grade.contrast([0, 2, 0, -1])
        self.assertEqual((result["wins"], result["ties"], result["losses"]), (1, 2, 1))
        self.assertEqual(result["saving"], 1)
        self.assertEqual(grade.contrast([0, 0])["percentile_95"], [0, 0])

    def test_missing_and_relabelled_donors_rejected(self):
        anchor = {
            "case": "example",
            "candidate_id": "a",
            "representative": "a",
            "kind": "binary",
            "job4": "50",
            "search2": "50",
        }
        donors = [
            {
                **anchor,
                "mode": mode,
                "shape": "id",
                "status": "skip",
                "start": "50",
                "sixth": "50",
                "terminal": "50",
            }
            for mode in grade.MODES["binary"]
        ]
        with patch.multiple(grade, CASES=["example"], ALL=["a"]):
            refs = grade.coverage([anchor], donors, donors, [anchor])
            self.assertEqual(len(refs), 1)
            for changed in (
                donors[:-1],
                donors[::-1],
                [{**d, "shape": "wrong"} for d in donors],
            ):
                with self.assertRaises(ValueError):
                    grade.coverage([anchor], donors, changed, [anchor])


if __name__ == "__main__":
    unittest.main()
