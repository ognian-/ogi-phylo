"""Finite small-system checks independent of archived search results."""

import unittest
from itertools import combinations, product

import flow_modular as m
import geo_residue as arithmetic
import numpy as np


class ModTest(unittest.TestCase):
    def test_graphs(self):
        edges = list(combinations(range(5), 2))
        rng = np.random.default_rng(42)
        for mask in range(1 << len(edges)):
            e = [v for j, v in enumerate(edges) if mask >> j & 1]
            for q in (2, 4):
                z, w, t = m.trellis(e, rng.permutation(5), q)
                self.assertEqual(z, m.brute(5, e, q))
                self.assertEqual(t, sum(w[:-1]) * q)
                d = m.degrees(5, e)[1]
                self.assertLessEqual(len(e) + z, d * m.cover(5, e))

    def test_complete(self):
        edges = list(combinations(range(7), 2))
        for q, opt in ((2, 9), (3, 0), (4, 13), (5, 0)):
            z = m.trellis(edges, range(7), q)[0]
            self.assertEqual(z, opt)
            self.assertEqual(z > 0, m.obstruction(7, edges, q))
        best = 999
        for counts in product(range(8), repeat=4):
            if sum(counts) != 7:
                continue
            row = [v for v, n in enumerate(counts) for _ in range(n)]
            best = min(best, sum((a + b - 1) % 4 for a, b in combinations(row, 2)))
        self.assertEqual(best, 13)
        self.assertEqual(m.cover(7, edges), 6)

    def test_reference(self):
        # The three foreground observations omit (0,0).
        rows = np.array([[0, 1, 1], [1, 0, 1]])
        self.assertEqual(m.conflicts(rows), [])
        self.assertEqual(m.conflicts(np.pad(rows, ((0, 0), (1, 0)))), [(0, 1)])

    def test_cut_formula(self):
        edges = [(0, 1), (0, 2), (1, 2), (2, 3), (3, 4), (1, 4)]
        order = (2, 0, 4, 1, 3)
        seen = set()
        cols = []
        cuts = [0]
        for v in order:
            cols.append(tuple(int(v in e) for e in edges))
            seen.add(v)
            for i, e in enumerate(edges):
                if v in e and set(e) <= seen:
                    cols.append(tuple(-int(j == i) for j in range(len(edges))))
            cuts.append(len(cols))
        for q in (2, 3, 4):
            mod = (q,) * len(edges)
            size = arithmetic.Subgroup(mod, cols).size
            predicted = [
                arithmetic.Subgroup(mod, cols[:k]).size
                * arithmetic.Subgroup(mod, cols[k:]).size
                // size
                for k in cuts
            ]
            self.assertEqual(predicted, m.trellis(edges, order, q)[1])


if __name__ == "__main__":
    unittest.main()
