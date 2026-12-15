"""Small independent signed-price and capacity checks for flow_shape_check."""

import unittest
from itertools import combinations

import numpy as np
from flow_shape_check import axis, forest, map_to, sankoff, verify


def prices(q, atoms):
    return [1 if len(atoms) == 2 else 0] * 15


class Replay(unittest.TestCase):
    def test_fractional_cycle(self):
        # Three overlapping unit excess conflicts require at least two
        # paid hits. Half-paying each pair uses each vertex once.
        cert = {
            "D": 2,
            "wide": False,
            "messages": [],
            "pay": [[0, [0, 1], 1], [0, [1, 2], 1], [0, [0, 2], 1]],
            "raw": 3,
            "lower": 2,
        }
        self.assertEqual(verify(cert, 4, 3, 0, prices), 2)
        for override in (
            {"D": 0},
            {"D": True},
            {"pay": cert["pay"] + [[0, [0, 1], 1]]},
            {"pay": [[0, [0, 0], 1]]},
            {"pay": [[0, [0, 1], 3]]},
            {"pay": [[0, [0, 1], 1.0]]},
            {"pay": [[0, [0, 1], -1]]},
            {"raw": 5},
            {"lower": 3},
        ):
            with self.assertRaises(ValueError):
                verify({**cert, **override}, 4, 3, 0, prices)

    def test_opposite_signs(self):
        # Rounding per factor gives +1 for a completely free graph.
        cert = {
            "D": 2,
            "wide": False,
            "messages": [[0, 1, [1, 1, 1]]],
            "pay": [],
            "raw": 0,
            "lower": 0,
        }
        self.assertEqual(verify(cert, 5, 3, 0, prices), 0)
        for m in (
            [0, 0, [1, 1, 1]],
            [0, 1, [1, 1]],
            [0, 1, [1.0] * 3],
            [0, 12, [1] * 3],
        ):
            with self.assertRaises(ValueError):
                verify({**cert, "messages": [m]}, 5, 3, 0, prices)

    def test_restrictions(self):
        names = tuple(range(6))
        self.assertEqual(len(forest(6)[0]), 945)
        for hub in combinations(names, 5):
            for quad in combinations(hub, 4):
                a = np.array(map_to(6, hub, quad))
                for tri in combinations(quad, 3):
                    b = np.array(map_to(6, quad, tri))
                    self.assertEqual(b[a].tolist(), map_to(6, hub, tri))
                    self.assertEqual(len(axis(6, tri)[1]), 3)

    def test_reference(self):
        tips = [[0, 1], [0, 2], [0, 3], [0, 0]]
        values = sankoff(tips, [2, 1])
        self.assertEqual(values.tolist(), [[1, 3]] * 15)


if __name__ == "__main__":
    unittest.main()
