"""Bounds and prediction boundary for pricing a six-tip panel."""

import unittest
from unittest.mock import patch

import memory_debit as md
import numpy as np


class PanelTests(unittest.TestCase):
    def test_integer_envelope(self):
        rng = np.random.default_rng(9987)
        for width in (3, 4, 5, 6):
            patterns = rng.integers(0, 3, size=(width, 7))
            w = np.arange(width) % 2 + 1
            f = md.feature(patterns, w)
            a = {"ranks": list(range(6)), "normal": list(enumerate(w)), "features": f}
            result = md.grade(patterns, [a])[0]
            self.assertLessEqual(f[0], result)
            self.assertLessEqual(result, f[1])
            # Rename all observed states, preserving the underlying partitions.
            permuted = np.array([2, 0, 1])[patterns]
            self.assertEqual(md.grade(permuted, [a])[0], result)
            np.testing.assert_array_equal(md.feature(permuted, w), f)

    def test_thresholds(self):
        p = md.law(
            np.array(
                [[0.0, -1.0, 2.0, 5.0], [-2.0, 0.0, 5.0, 1.0], [1.0, 2.0, 3.0, 4.0]]
            ),
            np.array([2, 0, 3]),
        )
        np.testing.assert_allclose(
            p, [[0, 0, 1, 0], [1, 0, 0, 0], [0.1, 0.2, 0.3, 0.4]]
        )
        thresholds = np.arange(4)
        prices = (np.arange(4)[None, :] > thresholds[:, None]) @ p.T
        self.assertTrue(np.all(np.diff(prices, axis=0) <= 0))

    def test_forecast_does_not_read_held_labels(self):
        rng = np.random.default_rng(3291)
        x = rng.random((64, 16))
        x[:, 0] = 0
        x[:, 1] = 4
        y = rng.integers(0, 4, len(x))
        h = np.tile(x, (2, 1))
        with patch.object(md, "grade", side_effect=AssertionError("oracle called")):
            got = md.forecast(x, y, h, np.zeros(len(h)), np.arange(len(x)) % 2)
        for mode in md.shared.MODES:
            self.assertEqual(len(set(got[mode])), md.SLOTS)


if __name__ == "__main__":
    unittest.main()
