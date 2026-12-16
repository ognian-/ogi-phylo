"""Small checks of direction, published-price accounting and source integrity."""

import unittest

from resume_panel_audit import rules
from resume_panel_grade import bootstrap, budget, compare


def row(case, method, arrival, score):
    return {
        "case": case,
        "method": method,
        "before": 100,
        "quoted": arrival,
        "first_work": 2,
        "first_score": 99,
        "rounds": 4,
        "arrival": arrival,
        "score": score,
        "work": 9,
        "common_work": 10,
        "prior_lower": 50,
        "retained_lower": 60,
        "witness_sha": "witness",
        "admission_sha": "admission",
        "producers": "p",
        **{f"search{j}": arrival if j < 4 else score for j in range(5)},
        **{f"work{j}": 5 + j for j in range(5)},
    }


class PanelTests(unittest.TestCase):
    def test_only_paid_scores(self):
        r = row("x", "active", 90, 80)
        self.assertEqual(
            [budget(r, k) for k in (0, 1, 2, 4, 5, 8, 9, 10)],
            [100, 100, 99, 99, 90, 90, 80, 80],
        )

    def test_pairing(self):
        a, b = row("x", "neutral", 99, 78), row("x", "active", 90, 82)
        s = compare([a], [b], "all")
        self.assertEqual(
            (s["arrival_saving"], s["saving"], s["ahead_lose"], s["losses"]),
            (9, -4, 1, 1),
        )
        self.assertEqual(tuple(bootstrap([3, 3, 3])), (9, 9))
        for name, value in (
            ("case", "y"),
            ("prior_lower", 51),
            ("common_work", 11),
            ("before", 101),
        ):
            with self.assertRaises(ValueError):
                compare([a], [{**b, name: value}], "all")

    def test_active_chain(self):
        self.assertEqual(rules("active"), ["neutral", "propagate"])
        self.assertEqual(rules("active-wide"), ["neutral", "wide"])
        self.assertEqual(rules("active-band"), ["neutral", "band"])
        self.assertEqual(rules("propagate"), ["propagate"])
        self.assertEqual(rules("ordinary"), [])


if __name__ == "__main__":
    unittest.main()
