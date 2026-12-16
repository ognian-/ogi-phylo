"""Small checks for signed margins, temporal selection and portfolio geometry."""

import unittest

import numpy as np
import reach_records as rr
from scipy.sparse import csr_matrix
from violation_controls import select, tail
from violation_pilot import choose, logdet


class TestViolation(unittest.TestCase):
    def test_equal_violations_different_lift(self):
        bank = rr.banks.Bank(
            4,
            0,
            csr_matrix([[1, 1, 0, 0], [-1, 0, 2, 0], [0, -1, 0, 2]]),
            np.array([2, 0, 0]),
            {},
        )
        points = np.array([[0, 2, 0, 1], [2, 0, 1, 0]], dtype=np.int64)
        self.assertEqual(bank.verify(points).tolist(), [3, 3])
        self.assertAlmostEqual(rr.solve(bank)[0], 3)
        for start, value in [(0, 3), (2, 4)]:
            # The same two columns of V give opposite answers to face exclusion.
            batch = rr.extend(bank, {(start,): 1, (start + 1,): 1})
            np.testing.assert_array_equal(
                np.maximum(0, -batch.evaluate(points)[-2:]), np.eye(2)
            )
            self.assertAlmostEqual(rr.solve(batch)[0], value)

    def test_logdet(self):
        features = np.array([[1.0, 0.0], [1, 0], [0, 1], [0, 0]])
        order = np.arange(4)
        q = np.ones(4)
        self.assertEqual(logdet(features, q, order, 3), [0, 2, 1])
        self.assertEqual(tail(features, q, order, 3, [0]), [0, 2, 1])

    def test_residual_factor(self):
        rng = np.random.default_rng(16)
        f = rng.normal(size=(11, 6))
        order = rng.permutation(len(f))
        q = rng.random(len(f)) + 1
        joint = logdet(f, q, order, 7)
        self.assertEqual(joint, tail(f, q, order, 7, joint[:4]))

    def test_prefix(self):
        rng = np.random.default_rng(250)
        history = [rng.random((24, j)) for j in range(1, 7)]
        a = choose(24, 6, history, csr_matrix((24, 0)), np.array([]), 3)
        b = select(history, 3)
        self.assertEqual(a["history"], b["direct"])
        for arm in [*a.values(), *b.values()]:
            self.assertEqual(len(set(arm)), 6)
        for arm in ["tail", "permuted"]:
            self.assertEqual(b[arm][:4], b["direct"][:4])

    def test_null_history(self):
        decisions = select([np.zeros((16, j)) for j in range(1, 5)], 19)
        for chosen in decisions.values():
            self.assertEqual(chosen, decisions["direct"])


if __name__ == "__main__":
    unittest.main()
