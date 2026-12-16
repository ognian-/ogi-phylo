"""Oracles for common root alignment, trajectory decomposition and payment."""

import unittest
from itertools import product

import numpy as np
from adapt_history import (
    features,
    layers,
    perturb,
    readouts,
    shared,
    shuffle,
    stacked,
    targets,
)
from adapt_history_fit import clips, rows, solve
from adapt_history_grade import check_labels, choose
from response_history_test import toy


class Trajectory(unittest.TestCase):
    def test_pulse(self):
        cost = np.array([[[13, 12, 10], [14, 14, 14]], [[16, 13, 13], [15, 11, 11]]])
        g, paid = perturb(cost)
        for i, k, d in product(range(len(g)), range(2), (1, 2, 3)):
            candidate = cost[i].copy()
            candidate[k] -= d
            hold, partner, both = candidate.min(0)
            self.assertEqual(g[i, k, d - 1], hold - both)
            self.assertEqual(paid[i, k, d - 1], min(hold, partner) - both)
            self.assertGreaterEqual(g[i, k, d - 1], paid[i, k, d - 1])

    def test_permutation(self):
        rng = np.random.default_rng(3534)
        x = rng.integers(0, 6, (5, 3, 7, 3, 4))
        known = np.ones(x.shape[:3], bool)
        known[:, 0, :2] = False
        mixed = shuffle(x, known)
        self.assertFalse(np.array_equal(x, mixed))
        for left, right, mask in zip(x, mixed, known, strict=True):

            def perm(rows, mask=mask):
                return sorted(
                    (mask[:, j].tobytes(), rows[:, j].tobytes())
                    for j in range(len(rows[0]))
                )

            self.assertEqual(perm(left), perm(right))

    def test_ridge_filter(self):
        rng = np.random.default_rng(1138)
        x = rng.normal(size=(11, 4))
        flow = rng.normal(size=(11, 2))
        ix = np.triu_indices(11, 1)
        for filt in (False, True):
            action, pairs = readouts([x], flow, ix, filt)
            k = x @ x.T
            w, v = np.linalg.eigh(k)
            if filt:
                k = (v * (w / (1 + w))) @ v.T
            np.testing.assert_allclose(action[:, 0], np.diag(k), atol=1e-8)
            np.testing.assert_allclose(action[:, 1:], k @ flow, atol=1e-8)
            np.testing.assert_allclose(pairs[:, 0], k[ix], atol=1e-8)

    def test_coupling(self):
        x = np.array([[3, 0, 1], [0, 2, 0], [3, 0, 1]])
        ix = np.triu_indices(3, 1)
        joint, uncoupled = shared(x, ix)
        for z, (i, j) in enumerate(zip(*ix, strict=True)):
            self.assertAlmostEqual(joint[z], np.maximum(x[i], x[j]).mean())
            self.assertAlmostEqual(uncoupled[z], np.maximum.outer(x[i], x[j]).mean())
        self.assertGreater(joint[0], uncoupled[0])
        self.assertLess(joint[1], uncoupled[1])

    def test_movement(self):
        old = toy([1, 0, 3], [(0, 1)])
        now = toy([0, 1, 2, 3], [(0, 1), (0, 2), (0, 3)])
        nxt = toy([2, 0, 3], [(0, 2)], [1])
        f = features([old, now])
        z, obs, immediate = stacked([old, now], f["pairs"])
        for i, (a, b) in enumerate(f["pairs"]):
            self.assertEqual(obs[i, 0, 0], 2 not in (a, b))
        for block in layers(z, obs):
            self.assertTrue(np.all(block[~obs[:, 0, 0], -6:] == 0))
        y = targets(now, nxt, f)
        check_labels(now, nxt, f, y)
        self.assertEqual(
            choose(np.array([3.0, 2.0, 2.0]), np.array([3, 5, 7]), np.array([0, 1, 1])),
            6,
        )
        np.testing.assert_equal(f["now"], immediate)

    def test_mixed_fit(self):
        rng = np.random.default_rng(893)
        x, y = rng.normal(size=(12, 3)), rng.normal(size=(12, 4))
        left = solve([rows(x[:6], y[:6]), rows(x[6:], y[6:])])
        right = solve([rows(x, y)])
        np.testing.assert_allclose(left, right)
        np.testing.assert_allclose(clips(np.array([[-1, 0.1, 3, -4]])), [[0, 0, 1, 0]])


if __name__ == "__main__":
    unittest.main()
