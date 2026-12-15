"""Dense checks of typed sibling choices without archived labels."""

import unittest
from copy import deepcopy

import flow_hull as h
import flow_spatial_test
import numpy as np
from numpy.testing import assert_allclose


def fixture():
    r = flow_spatial_test.fixture()
    for t in r["literals"].values():
        letters = np.frombuffer(bytes.fromhex(t[3]), np.int64)
        t[3] = bytes(1 << int(i) for i in letters).hex()
    return r


def words(trees, root, pooled=False):
    keys = {}
    for t in trees:
        if t.r == root:
            keys.setdefault(None if pooled else t.genome, []).append(t.bits)
    patterns = [[{(w >> i) & 1 for w in vv} for i in range(8)] for vv in keys.values()]
    return np.array(
        [
            w
            for w in range(256)
            if any(
                all(((w >> i) & 1) in col for i, col in enumerate(p)) for p in patterns
            )
        ]
    )


class Hull(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.record = fixture()
        cls.panel = h.prepare([cls.record])
        cls.X = np.random.default_rng(1265).normal(size=(1, 3, h.A, 23))

    def test_support(self):
        p = self.panel
        row, _, prefix, offers = h.ep.decode(self.record)
        K, g, _ = h.placement(p, self.X)
        gain, debt, scores, best = h.quote(p.ids, p.folded, g)
        _, gap, radius, _, alone = h.radii(p.ids[:, :-1], scores, best, K)
        for t, stage in enumerate(row["stages"]):
            previous = [prefix[j] for j in stage["input"]]
            for root in (0, 1):
                i = 2 * t + root
                # Explicit 16 one-hots plus shared fingerprint coordinates.
                vals = p.weights[i] @ self.X[0, t]
                norm = np.linalg.norm(vals, axis=-1, keepdims=True)
                vals = np.divide(
                    vals, norm, out=np.zeros_like(vals), where=norm > 1e-10
                )
                embed = np.concatenate((np.eye(16), vals), axis=1)
                full = embed[np.arange(8) * 2 + h.BITS.astype(int)].sum(axis=1)
                physical = words(previous, root)
                prices = g[i] @ h.BITS.T
                for a, key in enumerate(h.h.IDS):
                    selected = previous + offers[key]
                    now = words(selected, root)
                    relaxed = words(selected, root, True)
                    self.assertEqual(list(now), [v for v in p.ids[i, a] if v >= 0])
                    b = prices[:, now].max(axis=1)
                    assert_allclose(gain[i, a], b - prices[:, physical].max(axis=1))
                    assert_allclose(
                        debt[i, a], prices[:, relaxed].max(axis=1) - b, atol=1e-12
                    )
                    for d, s in enumerate(prices):
                        w = now[s[now].argmax()]
                        other = now[now != w]
                        if not len(other):
                            self.assertTrue(alone[i, a, d])
                            continue
                        losses = s[w] - s[other]
                        self.assertAlmostEqual(gap[i, a, d], float(losses.min()))
                        exact = (
                            losses / np.linalg.norm(full[other] - full[w], axis=1)
                        ).min()
                        self.assertAlmostEqual(radius[i, a, d], float(exact))

    def test_orthogonal_and_prefix(self):
        current = h.readouts(self.panel, self.X)
        rot = np.linalg.qr(np.random.default_rng(812).normal(size=(23, 23)))[0]
        changed = h.readouts(self.panel, self.X @ rot)
        alternate = deepcopy(self.record)
        alternate["row"]["stages"][2]["input"] = alternate["row"]["stages"][0]["input"]
        X = self.X.copy()
        X[:, 2] = 0
        later = h.readouts(h.prepare([alternate]), X)
        self.assertEqual(set(current), set(h.NAMES))
        for key, a in current.items():
            assert_allclose(a, changed[key], atol=1e-10)
            assert_allclose(a[:, :2], later[key][:, :2], atol=1e-10)
            self.assertEqual(a.shape, (1, 3, 11, 8))

    def test_degenerate(self):
        p = self.panel
        y = np.zeros_like(self.X)
        K, g, base = h.placement(p, y)
        assert_allclose(g, np.broadcast_to(base, g.shape))
        assert_allclose(K, np.tile(2 * np.eye(8), (6, 1, 1)))
        for v in h.readouts(p, y).values():
            self.assertTrue(np.all(np.isfinite(v)))
        y.flat[0] = np.inf
        with self.assertRaises(ValueError):
            h.readouts(p, y)


if __name__ == "__main__":
    unittest.main()
