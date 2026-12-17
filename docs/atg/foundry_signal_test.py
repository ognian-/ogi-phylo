"""Small instances probing signed complementarity and forecast isolation."""

import unittest

import numpy as np
from construct_records_bank import Bank
from foundry_face import Game
from foundry_signal import POLICIES, QUOTA, forecast, pair_rank, sketch, training
from foundry_signal_value import values
from scipy.sparse import csr_matrix


def example():
    a = csr_matrix([[1, 1], [1, 1], [0, 1], [1, 0]] + [[1, 0]] * 28, dtype=np.int64)
    g = Game(Bank(2, 0, a, np.array([1, 2, 1, 1] + [1] * 28), {}))
    mass = np.zeros(len(g.ids))
    mass[0] = 1
    return g, (np.array([0]), np.array([1.0, 0.0]), mass)


class TestSignal(unittest.TestCase):
    def test_constant_direction(self):
        matrix = csr_matrix(
            [[1.0, 1.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]
        )
        y = sketch(matrix, np.array([0]), np.array([True, True, False]))
        self.assertLess(np.linalg.norm(y[0]), 1e-8)
        self.assertGreater(np.linalg.norm(y[1]), 0.1)
        np.testing.assert_allclose(y[1], -y[2], atol=1e-8)
        self.assertEqual(np.linalg.norm(y[3]), 0)

    def test_zero_deficit_partner(self):
        ids = np.arange(QUOTA + 1)
        s = np.ones(len(ids))
        y = np.ones((len(ids), 1))
        s[-1], y[-1, 0] = 0, -1
        ranked = pair_rank(ids, s, y, ids)
        self.assertIn(ids[-1], ranked[:QUOTA])
        self.assertEqual(set(ranked), set(ids))
        s[-1] = -2
        self.assertNotIn(ids[-1], pair_rank(ids, s, y, ids)[:QUOTA])

    def test_causal(self):
        g, frame = example()
        x, r, _, s = forecast(g, frame, [], [])
        self.assertEqual(r["contact"][0], 1)
        self.assertEqual(tuple(sorted(r)), tuple(sorted(POLICIES)))
        self.assertEqual(s[3], 0)
        data = training(x, r, 0, np.array([2, 3]), np.array([0.5, 0.5]))
        self.assertEqual(np.count_nonzero(data["Y"]), 2)
        _, r2, _, _ = forecast(g, frame, [s], [data])
        for name in POLICIES:
            np.testing.assert_array_equal(np.sort(r2[name]), g.ids[1:])

    def test_fixed_payment(self):
        g, frame = example()
        expected = values(g, frame[2], np.array([1]))[0]
        self.assertAlmostEqual(expected, 1.0)
        self.assertAlmostEqual(g.solve(np.array([0, 1]))[0], 1 + expected)


if __name__ == "__main__":
    unittest.main()
