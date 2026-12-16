"""Small independent checks for continuation prices and propagation controls."""

import unittest
from itertools import product

import numpy as np
from construct_spectral_graph import Landscape, operator, transitions
from phase_tie_repair import rooted


def nni(t):
    if isinstance(t, str):
        return
    for a, b in (t, t[::-1]):
        if not isinstance(a, str):
            for x, y in (a, a[::-1]):
                yield (x, (y, b))
            for u in nni(a):
                yield (u, b)


def column(t, parent, row):
    if isinstance(t, str):
        return int(parent != row[t])
    return min(int(x != parent) + sum(column(k, x, row) for k in t) for x in "AC")


class TransitionsTest(unittest.TestCase):
    def test_control(self):
        a = np.array([[2, 1, 1], [1, 0, 4], [0, 0, 0]])
        raw, spec = operator(a)
        for k, s in zip((raw, spec), operator(a, True), strict=True):
            eig = np.linalg.eigvalsh(k)
            self.assertTrue(np.all(eig >= -1e-12) and eig.max() <= 1 + 1e-12)
            np.testing.assert_allclose(eig, np.linalg.eigvalsh(s), atol=1e-12)
        np.testing.assert_allclose(spec @ (np.eye(3) + raw), 2 * raw, atol=1e-12)
        prices, _, _ = transitions(a, np.array([2, 4, 8]))
        np.testing.assert_array_equal(prices["direct"], [6, 9, 8])
        for v in prices.values():
            self.assertEqual(v[-1], 8)

    def test_exact(self):
        t = (("a", "b"), ("c", ("d", "e")))
        for row in product("AC", repeat=5):
            leaves = dict(zip("abcde", row, strict=True))
            graph = Landscape({"reference": "A", "leaves": leaves})
            expected = {}
            base = column(t, "A", leaves)
            self.assertEqual(graph.score(t), base)
            for u in nni(t):
                change = base - column(u, "A", leaves)
                if change > 0:
                    expected[rooted(u)] = change
            got = {rooted(tree): score for score, tree in graph.moves(t).values()}
            self.assertEqual(expected, got)
            for _, tree, gain in graph.features(t)[0].values():
                self.assertEqual(base - gain, column(tree, "A", leaves))


if __name__ == "__main__":
    unittest.main()
