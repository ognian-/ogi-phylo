"""Small tests of the forecast barrier and independent score and proof accounting."""

import unittest

from reach_panel_child_grade import contrast as drop
from reach_panel_grade import bootstrap, budget, endpoints, same_literal
from reach_panel_runs import MODELS, TARGETS, choices


class Checks(unittest.TestCase):
    def test_decision_integrity_and_fallback(self):
        specs = [{"case": c} for c in ("a", "b")]
        rows = [{"case": "a", "parent": p, "price": 90} for p in ("p001", "p000")]
        predictions = [
            {
                "case": "a",
                "method": r["parent"],
                "model": m,
                "work": 3,
                **dict.fromkeys(TARGETS, 90),
            }
            for r in rows
            for m in MODELS
        ]
        decisions = [
            {"case": c, "model": m, "parents": n, **dict.fromkeys(TARGETS, p)}
            for c, n, p in (("a", 2, "p000"), ("b", 0, "ordinary"))
            for m in MODELS
        ]
        choices(rows, specs, predictions, decisions)
        for bad in (
            predictions[:-1],
            [{**predictions[0], "work": -1}, *predictions[1:]],
            [{**predictions[0], "arrival": 89}, *predictions[1:]],
        ):
            with self.assertRaises(ValueError):
                choices(rows, specs, bad, decisions)
        with self.assertRaises(ValueError):
            choices(
                rows,
                specs,
                predictions,
                [*decisions[:-1], {**decisions[-1], "search4": "p000"}],
            )
        with self.assertRaises(ValueError):
            choices(
                rows,
                specs,
                predictions,
                [{**decisions[0], "utility": "p001"}, *decisions[1:]],
            )

    def test_cumulative_publications(self):
        r = {
            "before": 100,
            **{f"work{i}": 2 * i + 1 for i in range(5)},
            **{f"search{i}": 95 - i for i in range(5)},
        }
        self.assertEqual(
            [budget(r, k) for k in (0, 1, 2, 3, 7, 9, 10)],
            [100, 95, 95, 94, 92, 91, 91],
        )
        self.assertEqual(tuple(bootstrap([2, 2, 2])), (6, 6))

    def test_owner_retention_and_unresolved_attempt(self):
        r = {
            "case": "x",
            "parent": "p000",
            "score": 50,
            "before": 60,
            "witness_sha": "w",
            "prior_lower": 26,
            "retained_lower": 35,
        }
        a = {
            "case": "x",
            "score": 60,
            "alignment": "obs",
            "reference": "ref",
            "prior": 26,
            "terminal_lower": 30,
            "terminal_status": "verified",
            "production": 1,
            "verification": 2,
            "proof_sha": "original",
        }
        b = {
            **a,
            "method": "p000",
            "score": 50,
            "literal_sha": "w",
            "owner_sha": "g",
            "terminal_lower": 34,
            "proof_sha": "new",
        }
        pair = endpoints(r, a, b)
        self.assertEqual(
            (
                pair["signed"],
                pair["apparent_gain"],
                pair["matched_gain"],
                pair["added_after_live"],
                pair["retained"],
            ),
            (4, 8, 4, 0, 35),
        )
        skipped = endpoints(
            r, a, {**b, "terminal_status": "unresolved", "terminal_lower": 999}
        )
        self.assertEqual((skipped["signed"], skipped["retained"]), (None, 35))
        with self.assertRaises(ValueError):
            endpoints(r, a, {**b, "alignment": "other"})
        with self.assertRaises(ValueError):
            endpoints(r, a, {**b, "terminal_lower": 51})
        [shared] = same_literal([pair, {**skipped, "grammar": "other"}])
        self.assertEqual(
            (shared["grammars"], shared["verified"], shared["max_lower"]), (2, 1, 34)
        )

    def test_literal_matters(self):
        with self.assertRaises(ValueError):
            drop(
                {"case": "a", "before": 5, "quoted": 3, "child_sha": "one"},
                {"case": "a", "before": 5, "quoted": 3, "child": "two"},
            )


if __name__ == "__main__":
    unittest.main()
