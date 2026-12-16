"""Small exact checks for the point interventions and retained-recipe diagnostics."""

import unittest
from fractions import Fraction

from phase_records_effects import decode, evaluate, gaps
from phase_records_points import permute


class PriceControls(unittest.TestCase):
    def test_scramble(self):
        raw = b"POINTS1 2 6\n4 0 0 2 0 5\n1 0 3 2 0 0\n"
        shuffled = permute(raw, 91)
        self.assertNotEqual(raw, shuffled)
        self.assertEqual(shuffled, permute(raw, 91))
        original, alternate = decode(raw), decode(shuffled)
        self.assertCountEqual(zip(*original), zip(*alternate))
        self.assertTrue(all(x[1] == x[4] == 0 for x in alternate))

    def test_fixed_mixture(self):
        # The two complementary rows separate the training pool jointly.
        # Both admit equality on the restored point.
        rows = {10: ({1: 2}, 2), 11: ({2: 1}, 1)}
        train = [[0, 1], [1, 0]]
        summary, game = evaluate(rows, train, [[0, 2]], [[1, 1]])
        self.assertEqual(game["row_ordinals"], [10, 11])
        self.assertEqual(summary["training_covered"], 2)
        self.assertEqual(summary["held_covered"], 1)
        self.assertEqual(summary["restored_covered"], 0)
        self.assertEqual(summary["trained_margin"], "1/2")
        self.assertEqual(summary["held_margin"], "0")
        self.assertEqual(summary["restored_margin"], "0")
        self.assertEqual(summary["bundle_size"], 2)
        self.assertEqual(gaps({1: ({2: 3}, 2)}, [[5, 1]]), [[Fraction(-1, 3)]])

    def test_no_candidates(self):
        stats, game = evaluate({}, [[0]], [[0]], [[0]])
        self.assertFalse(game)
        self.assertEqual(stats["training_covered"], 0)
        self.assertIsNone(stats["held_margin"])


if __name__ == "__main__":
    unittest.main()
