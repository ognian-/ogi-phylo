"""Small end-to-end invariants for the E3-E4 action-panel analysis."""

import unittest
from itertools import combinations

import flow_confirm
import flow_grid
import flow_kernel as kernel
import flow_panel
import flow_predict as fp
import frontier_trials
import geo_hull
import numpy as np
import survive_predict as sp


class Filters(unittest.TestCase):
    def setUp(self):
        self.x = np.random.default_rng(2831).normal(size=(6, 3, sp.H, 5))

    def test_explicit_lift(self):
        z = np.stack(
            [self.x[..., i] * self.x[..., j] for i, j in combinations(range(5), 2)], -1
        )
        np.testing.assert_allclose(
            kernel.gram(self.x, True), z @ z.swapaxes(-1, -2), atol=1e-10
        )

    def test_tied_cutoff_includes_entire_band(self):
        q = np.linalg.qr(self.x[0, 0, :4, :4])[0]
        m = (q * np.array([0, 2, 2, 4])) @ q.T
        f = kernel.filters(m, False)
        np.testing.assert_allclose(f["svd"], q[:, 1:] @ q[:, 1:].T, atol=1e-12)
        np.testing.assert_allclose(
            f["ridge"], np.linalg.solve(m + 2 * np.eye(4), m), atol=1e-12
        )
        empty = np.zeros_like(m)
        np.testing.assert_array_equal(kernel.filters(empty, False)["svd"], empty)
        np.testing.assert_array_equal(kernel.filters(empty, True)["heat"], np.eye(4))

    def test_permutation_and_prefix_independence(self):
        load = self.x[..., :2]
        order = np.random.default_rng(112).permutation(sp.H)
        expected = kernel.readouts((4, load), self.x)
        changed = self.x[:, :, order].copy()
        changed[-1] *= 17
        found = kernel.readouts((4, load[:, :, order]), changed)
        self.assertEqual(len(expected), 12)
        for k, m in expected.items():
            np.testing.assert_allclose(m[:-1, :, order], found[k][:-1], atol=1e-9)

    def test_whitening_never_fits_a_test_transition(self):
        a = fp.lag_projection(self.x, 4)
        x = self.x.copy()
        x[-1, -1] *= 100
        b = fp.lag_projection(x, 4)
        np.testing.assert_array_equal(a[:, :2], b[:, :2])
        np.testing.assert_array_equal(a[:-1], b[:-1])
        np.testing.assert_array_equal(
            fp.lag_projection(np.ones_like(x), 4), np.zeros((*x.shape[:3], 1))
        )

    def test_matched_proof_view(self):
        for seed in range(5):
            data = frontier_trials.data(f"flow-qualification-{seed}")
            floor = flow_panel.triple_prices(data)
            full = geo_hull.Messages(data).cost
            self.assertEqual(floor.shape, (256,))
            self.assertTrue(np.all(floor <= full))

    def test_unchanged_control_and_price(self):
        v = np.tile(np.arange(sp.H), (3, 1))
        gains = v // 3
        base = np.array([sp.H, 3, 10])
        np.testing.assert_array_equal(fp.tie(base, gains, v), [sp.H, 5, 10])
        np.testing.assert_array_equal(
            fp.tie(base, gains, np.zeros_like(v)), [sp.H, 3, 9]
        )

    def test_selected_configuration(self):
        i = flow_confirm.INDEX
        self.assertEqual(flow_grid.ALL[i], flow_confirm.CONFIG)
        counts = [
            sum(row[1] in v for row in flow_grid.ALL)
            for v in flow_grid.MODULES.values()
        ]
        self.assertEqual(sum(counts), 1594)
        self.assertEqual(len(set(flow_grid.ALL)) - sum(counts), 64)


if __name__ == "__main__":
    unittest.main()
