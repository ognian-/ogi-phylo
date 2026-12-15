"""Small algebraic checks on the two-stage readout and intervention rules."""

import unittest

import diverge_predict as model
import numpy as np
from diverge_panel import I, J, N
from numpy.testing import assert_allclose, assert_array_equal


class Predict(unittest.TestCase):
    def test_project_to_actions(self):
        value = np.random.default_rng(731).normal(size=(14, N))
        # An action potential has a unique reconstruction after fixing hold.
        pairs = model.difference(value)
        assert_allclose(model.potential(pairs), value - value[:, [-1]], atol=1e-12)

        # A vote around a cycle changes no action's net advantage.
        cycle = np.zeros_like(pairs)
        for i, j in [(0, 3), (3, 5), (5, 0)]:
            cycle[:, (I == min(i, j)) & (J == max(i, j))] = 1 if i < j else -1
        assert_allclose(
            model.potential(pairs + cycle), model.potential(pairs), atol=1e-12
        )

    def test_no_test_scores_in_pair_fit(self):
        rng = np.random.default_rng(817)
        x = rng.normal(size=(model.TRAIN + 4, len(I), 3))
        y = rng.normal(size=(model.TRAIN, len(I)))
        divergent = rng.random(size=y.shape) < 0.3
        fit = model.paired_ridge(x, y, divergent)
        y[~divergent] = 1e5
        assert_allclose(fit, model.paired_ridge(x, y, divergent))
        # Exchanging both actions must negate the forecast.
        x[model.TRAIN :] *= -1
        assert_allclose(-fit, model.paired_ridge(x, y, divergent))

    def test_direct_ties_and_hold(self):
        # The challenger wants action 3, then 1. Only actions 0 and 1
        # share the first action's installation price.
        d = np.zeros((3, N))
        d[:, 0] = [2, 0.5, 0.49]
        other = np.zeros_like(d)
        other[:, 3] = 9
        other[:, 1] = 5
        early = np.zeros((3, N - 1))
        early[:, :2] = 1
        picks = model.policies(
            {"direct": model.difference(d), "other": model.difference(other)}, early
        )
        assert_array_equal(picks["direct"], [0, N - 1, N - 1])
        assert_array_equal(picks["other"], [3, 3, 3])
        assert_array_equal(picks["other_tie"], [1, N - 1, N - 1])


if __name__ == "__main__":
    unittest.main()
