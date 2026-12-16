"""Small reproducible checks for shape nomination at alternate dual prices."""

import unittest
from fractions import Fraction as F
from types import SimpleNamespace

from adapt_face_lp import Face
from adapt_separate import nonnegative
from adapt_separate_points import spread, validate
from adapt_separate_trial import controls, margin, mix


class Separation(unittest.TestCase):
    def test_clipped_prices(self):
        rows = {"sum": ({4: 1, 8: 1}, 2)}
        face = Face(rows, 2)
        point = dict(zip(face.ids, spread(face, [4, 8]), strict=True))
        self.assertEqual(point, {4: 1, 8: 1})
        ledger = SimpleNamespace(base=1)
        self.assertEqual(validate(ledger, rows, 3, point), 0)
        with self.assertRaisesRegex(ValueError, "infeasible"):
            validate(ledger, rows, 3, {4: F(1), 8: F(1) - F(1, 10**12)})

    def test_point_combinations(self):
        prices = dict(controls([{4: 2}, {7: 2}, {4: 1, 7: 1}]))
        self.assertEqual(prices["envelope3"], {4: 2, 7: 2})
        self.assertEqual(prices["mean3"], {4: 1, 7: 1})
        row = {"factors": [[4, 2], [8, 1]], "rhs": 3}
        self.assertEqual(margin(row, prices["mean3"]), F(1, 2))
        self.assertEqual(margin(row, prices["envelope3"]), F(-1, 2))

    def test_complementary_violations(self):
        matrix = [[F(0), F(1)], [F(1), F(0)]]
        self.assertEqual(max(map(min, matrix)), 0)
        game = mix(matrix)
        self.assertEqual(game["lower"], "1/2")
        self.assertEqual(game["upper"], "1/2")
        self.assertEqual(dict(game["row_weights"]), {0: "1/2", 1: "1/2"})

    def test_prices(self):
        self.assertEqual(nonnegative(-1e-10), 0.0)
        for bad in (float("nan"), float("inf"), -0.5):
            with self.assertRaises(ValueError):
                nonnegative(bad)


if __name__ == "__main__":
    unittest.main()
