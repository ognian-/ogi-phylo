"""Small algebra and invariance checks for the temporal risk filter."""

import unittest

import numpy as np

import phase_spectral as m


class Forecast(unittest.TestCase):
    def setUp(self):
        random = np.random.default_rng(77)
        self.w = np.array([0.2, 0.3, 0.2, 0.3])
        self.p = random.integers(30, 70, (4, 3, 5))
        self.tie = np.zeros((4, 3, 4))
        self.tie[:, :, 3] = 1

    def test_constant(self):
        # Even large common cost changes cannot create action contrast.
        common = np.arange(4)[:, None, None] + np.arange(3)[None, :, None]
        out = m.model(self.w, self.p * 0 + common, self.tie, 0)
        for key in m.METHODS:
            self.assertFalse(out[key].any())

    def test_direct_and_common_drift(self):
        actual = m.model(self.w, self.p, self.tie, 0)
        end = self.p[..., -1]
        loss = end - end.min(axis=1, keepdims=True)
        downside = np.maximum(0, loss - self.w @ loss)
        np.testing.assert_array_equal(actual["direct"], np.rint(m.SCALE * downside))
        drift = np.arange(20).reshape(4, 1, 5)
        shifted = m.model(self.w, self.p + drift, self.tie, 0)
        # Shuffling independently per action deliberately breaks common drift.
        self.assertFalse(np.array_equal(actual["shuffle"], shifted["shuffle"]))
        for key in ("direct", "raw", "spectral"):
            self.assertEqual(actual[key].dtype, np.uint64)
            np.testing.assert_array_equal(actual[key], shifted[key])

    def test_alias_and_order(self):
        self.p[:, 0] = self.p[:, 1]
        actual = m.model(self.w, self.p, self.tie, 0)
        for key in m.METHODS:
            np.testing.assert_array_equal(actual[key][:, 0], actual[key][:, 1])
        order = np.array([2, 0, 3, 1])
        perm = m.model(self.w[order], self.p[order], self.tie[order], 0)
        for name in ("direct", "raw", "spectral"):
            np.testing.assert_array_equal(actual[name][order], perm[name])

    def test_kernel(self):
        raw, spec = m.gram(self.w, [self.p])
        np.testing.assert_allclose(spec @ (np.eye(4) + raw), 2 * raw, atol=1e-10)
        np.testing.assert_allclose(spec @ np.sqrt(self.w), 0, atol=1e-10)
        for op in (raw, spec):
            ev = np.linalg.eigvalsh(op)
            self.assertGreaterEqual(ev.min(), -1e-10)
            self.assertAlmostEqual(ev.max(), 1)


if __name__ == "__main__":
    unittest.main()
