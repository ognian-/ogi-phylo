"""Path-transfer controls including non-implications of a disjoint label."""

import unittest
from itertools import combinations

import numpy as np
from reversals_growth_packing import clique
from reversals_growth_paths import resolve
from reversals_growth_union import dominators


class Controls(unittest.TestCase):
    def test_exact_after_reduction(self):
        for bits in range(64):
            graph = np.eye(4, dtype=bool)
            for k, (i, j) in enumerate(combinations(range(4), 2)):
                graph[i, j] = graph[j, i] = bool(bits & (1 << k))
            ids = dominators(graph)
            for target in range(1, 5):
                exact = any(
                    graph[list(p)][:, list(p)].all()
                    for p in combinations(range(4), target)
                )
                packed, _ = clique(graph[ids][:, ids], target, 100)
                self.assertEqual(bool(packed), exact)

    def test_one_way_witness(self):
        paths = np.array([[0, 1], [2, 3], [4, 5]])
        classes = np.tile(np.arange(6), (1, 3, 1))
        classes[0, 0, 2:4] = 2
        certified = resolve(classes, paths)[0]
        self.assertTrue(certified[0, 1])
        self.assertTrue(certified[1, 0])
        self.assertFalse(certified[0, 2])
        self.assertFalse(certified[1, 2])


if __name__ == "__main__":
    unittest.main()
