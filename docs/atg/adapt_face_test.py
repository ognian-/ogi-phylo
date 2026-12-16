"""Small adversarial examples for optimal-face separation and exact upper checks."""

import unittest
from fractions import Fraction as Q
from types import SimpleNamespace

import numpy as np
from adapt_face_bank import add
from adapt_face_check import rationalize, verify_dual
from adapt_face_lp import Face
from adapt_face_mix import saddle, scores, site_point


class Pricing(unittest.TestCase):
    def setUp(self):
        self.rows = {"old": ({1: 1, 2: 1}, 1)}
        self.model = Face(self.rows, 1)

    def test_complementary_scaled(self):
        # The old value can be preserved for either single row in isolation.
        rows = {"a": ({1: 1}, 1), "b": ({2: 3}, 3)}
        for name, row in rows.items():
            val, _, _ = self.model.solve({name: row}, True)
            self.assertAlmostEqual(val, 0)
        gap, point, w = self.model.solve(rows, True)
        self.assertAlmostEqual(gap, 0.5)
        self.assertEqual(point, {1: 0.5, 2: 0.5})
        self.assertEqual(w, {"a": 0.5, "b": 0.5})
        self.assertAlmostEqual(self.model.solve(rows)[0], 2)

    def test_tied_face_slack(self):
        gap, point, _ = self.model.solve({"a": ({1: 2}, 1)}, True)
        self.assertAlmostEqual(gap, -0.5)
        self.assertEqual(point, {1: 1})

    def test_sampled_complementarity(self):
        a, b = [site_point([(1, "1"), (2, "0")]), site_point([(2, "1")])]
        rows = [{"rhs": 1, "factors": [[1, 1]]}, {"rhs": 2, "factors": [[2, 2]]}]
        g = scores(rows, [a, b])
        self.assertEqual(g.min(axis=1).max(), 0)
        w, margin = saddle(g)
        np.testing.assert_allclose(w, [0.5, 0.5])
        self.assertAlmostEqual(margin, 0.5)

    def test_duplicate_debit(self):
        old = {"ranks": [0, 1, 2, 3], "factors": [[1, 1], [2, 1]], "rhs": 1}
        pool = {}
        add(pool, [old, old])
        self.assertEqual(len(pool), 1)
        for invalid in (
            {"ranks": [0, 0, 2, 3]},
            {"factors": [[1, 1], [1, 1]]},
            {"rhs": 2},
        ):
            with self.assertRaises(ValueError):
                add(pool, [old | invalid])

    def test_ledger(self):
        # The occurrence column is priced but does not enter the objective.
        o = (1, 3)
        rows = self.rows | {"a": ({1: 1, o: -1}, 0), "b": ({o: 3}, 1)}
        ledger = SimpleNamespace(base=10)
        point = {1: 0.3333333334, 2: 0.6666666666, o: 0.3333333334}
        vector = rationalize(rows, point, Q(11), ledger.base)
        verify_dual(ledger, rows, vector, Q(11))
        with self.assertRaises(ValueError):
            verify_dual(ledger, rows, vector, Q(10))
        with self.assertRaises(ValueError):
            verify_dual(ledger, rows, vector + vector[:1], Q(11))
        with self.assertRaises(ValueError):
            verify_dual(ledger, rows | {"c": ({2: 1}, 1)}, vector, Q(11))


if __name__ == "__main__":
    unittest.main()
