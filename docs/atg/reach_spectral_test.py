"""Small neutral-parent and regression checks."""

import unittest
from itertools import product

import numpy as np
from reach_spectral import (
    STEPS,
    TARGETS,
    choices,
    conflict,
    incidence,
    monotone,
    summaries,
)
from reach_spectral_crossfit import crossfit, fit, fold
from reach_spectral_grade import opportunity
from reach_spectral_paired import paired


class ReachTests(unittest.TestCase):
    def test_intersection(self):
        for x, y in product(range(4), repeat=2):
            a = (x & 1, (x >> 1) & 1)
            b = (y & 1, (y >> 1) & 1)
            self.assertEqual(conflict(a, b), int(bool(x and y and x & y == 0)))

    def test_legal_path(self):
        parent = [
            {"parent": label, "before": 10, "price": price}
            for label, price in (("x", 5), ("y", 7))
        ]

        def arc(name, col, gain, reply, ref, alt):
            return {
                "parent": name,
                "split": col,
                "gain": gain,
                "reply_gain": reply,
                "mask_ref": ref,
                "mask_alt": alt,
                "novel": 1,
                "reply_count": 1,
                "parent_flip": 1,
            }

        arcs = [
            arc("x", 1, 3, 2, 1, 2),
            arc("x", 2, 1, 0, 3, 0),
            arc("y", 1, 1, 2, 2, 1),
        ]
        a, z = incidence(parent, arcs)
        np.testing.assert_array_equal(a, [[5, 1], [3, 0]])
        np.testing.assert_array_equal(z[:, :, -1], [[2, 0], [2, 0]])
        output = summaries(a, z)
        z[1, 1] = 10000
        self.assertEqual(output, summaries(a, z))
        self.assertEqual(output["direct"][0][0], 3)
        self.assertEqual(output["direct"][1][0], 3)
        for t in output.values():
            self.assertAlmostEqual(t[1][0], 3)
            self.assertAlmostEqual(t[0][-2], t[1][-2])

    def test_paired_marginal(self):
        parents = [{"parent": "x", "before": 10, "price": 6}]
        common = {
            "parent": "x",
            "gain": 1,
            "novel": 1,
            "mask_ref": 1,
            "mask_alt": 0,
            "parent_flip": 1,
        }
        arcs = [
            {**common, "split": "one", "reply_count": 2, "reply_gain": 3},
            {**common, "split": "two", "reply_count": 0, "reply_gain": 0},
        ]
        replies = [
            {"parent": "x", "split": "one", "reply_split": str(i), "reply_gain": i}
            for i in [3, 2]
        ]
        paths = paired(parents, arcs, replies)
        singles = summaries(*incidence(parents, arcs))
        # Direct weight per path gives two votes to the first split.
        # The null reply on the other split contributes one vote.
        self.assertEqual(paths["direct"][0][0], 3.0)
        self.assertEqual(singles["direct"][0][0], 2.5)

    def test_no_lost_progress(self):
        self.assertEqual(monotone([2, -4, 1]), [0, 0, 1])
        self.assertEqual(monotone([3, 1, 8]), [2, 2, 8])
        self.assertEqual(monotone([2, 1, 0]), [1, 1, 1])

    def test_empty_and_ties(self):
        trials = [
            {"case": "z", "method": k, "model": "price", **{t: 0.0 for t in TARGETS}}
            for k in ["p001", "p000"]
        ]
        rows = list(choices({"a": {}, "z": {}}, trials))
        self.assertTrue(all(rows[0][s] == "ordinary" for s in STEPS))
        self.assertTrue(all(rows[len(rows) // 2][s] == "p000" for s in STEPS))

    def test_equal_founder_weights(self):
        x = {"a": np.array([[0.0], [1]]), "b": np.array([[2.0], [-4], [9]])}
        y = {"a": np.array([[3.0], [5]]), "b": np.array([[1.0], [7], [8]])}
        fitted = fit(x, y)
        # Repeating every candidate in one founder changes neither the
        # founder's centered moments nor its relative regression weight.
        for data in (x, y):
            data["b"] = np.repeat(data["b"], 3, axis=0)
        np.testing.assert_allclose(fitted, fit(x, y))

    def test_fold_exclusion(self):
        cases = [f"test-{i:03d}" for i in range(16)]
        x = {c: np.array([[0.0], [1.0]]) for c in cases}
        y = {c: np.array([[1.0], [2.0]]) for c in cases}
        original = crossfit(x, y)
        y[cases[0]][0, 0] = 100.0
        altered = crossfit(x, y)
        for c in cases:
            self.assertEqual(np.array_equal(original[c], altered[c]), fold(c) == 0)

    def test_endpoint_grouping(self):
        from reach_spectral import MODELS

        arms = ["p000", "p001", "p002"]
        rows = {
            ("case", a): {
                "arrival": 5 + int(i == 2),
                "child": int(i == 2),
                "search4": 4 - i,
                "witness": i,
                "work": i,
            }
            for i, a in enumerate(arms)
        }
        decisions = {("case", m): {"search4": "p000"} for m in MODELS}
        report = next(opportunity({"case": arms}, rows, decisions))
        self.assertEqual(report["repeated_new_score"], 1)
        self.assertEqual(report["children"], 2)
        self.assertEqual(report["cheapest_regret"], 1)
        self.assertEqual(report["nominated_regret"], 2)


if __name__ == "__main__":
    unittest.main()
