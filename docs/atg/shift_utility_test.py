"""Small checks for affordability, cost units and the constant-control fit."""

import unittest

import numpy as np
from shift_utility import CAP, labels, ridge


class UtilityTest(unittest.TestCase):
    def test_envelope(self):
        r = {
            "arrival": 100,
            "score": 84,
            "jobs": 8,
            "work": 45_000_000,
            "paths_work": 20_000_000,
        }
        for j in range(5):
            r[f"work{j}"] = 5_000_000 + 10_000_000 * j
            r[f"search{j}"] = 100 - 4 * j
        entry = {"admission": 100, "paid": 14_000_000, "wide": 20_000_000, "hold": 106}
        result = labels(entry, r)
        self.assertEqual(result, [16, 45, 20, 7, 8])
        entry["wide"] = CAP - entry["paid"] - r["work3"]
        self.assertEqual(labels(entry, r)[4], 12)
        entry["wide"] = CAP
        self.assertEqual(labels(entry, r)[4], -6)

    def test_ridge(self):
        y = [[6.0, 5.0, 4.0, 5.0], [4.0, 10.0, 5.0, 2.0]]
        np.testing.assert_array_equal(ridge([[], []], y), [[5.0, 7.5, 4.5, 3.5]])
        b = np.array(ridge([[1.0, 2.0], [1.0, 4.0]], y))
        np.testing.assert_allclose(b[:, 0] - b[:, 1] / 5, b[:, 3], atol=1e-10)
        np.testing.assert_array_equal(b[1], 0)


if __name__ == "__main__":
    unittest.main()
