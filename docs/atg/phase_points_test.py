"""Small exact checks for dense point projections and projected clique pricing."""

import unittest
from fractions import Fraction
from itertools import product

import numpy as np

import phase_points as points
from flow_shape_check import sankoff
from phase_points_cliques import fitch, panel
from phase_points_tableau import reduce


class WitnessTest(unittest.TestCase):
    def test_orbit(self):
        rows = {
            0: ({1: 1, 3: 1, (4, 0): -1}, 3),
            1: ({1: Fraction(1, 2), 3: Fraction(1, 2)}, 2),
        }
        point = {1: 4, (4, 0): 1}
        variants = list(points.orbit(rows, point, 1040, 24))
        self.assertIn({3: 4, (4, 0): 1}, variants)
        self.assertIn({1: 2, 3: 2, (4, 0): 1}, variants)
        for q in variants:
            self.assertEqual(points.adapt_pack.prove_point(rows, 0, q), 4)
        self.assertEqual(
            points.checked(3, rows, 0, 4, [point]), b"POINTS1 1 3\n4 0 0\n"
        )
        for bad in (
            [point, point],
            [{1: 4, (4, 0): 2}],
            [{2: 4}],
            [{1: 3}],
            [{1: 4.0}],
        ):
            with self.assertRaises((ValueError, RuntimeError, AssertionError)):
                points.checked(3, rows, 0, 4, bad)

    def test_fitch(self):
        words = list(product(range(3), repeat=5))
        costs = sankoff(
            [list(c) for c in zip(*words, strict=True)][:-1], [w[-1] for w in words]
        )
        for j, w in enumerate(words):
            got = fitch(tuple(1 << i for i in w))
            np.testing.assert_array_equal(got, costs[:, j] - len(set(w)) + 1)

    def test_reference(self):
        masks = {1: [(0b00011, 0b11100)], 2: [(0b00101, 0b11010)]}
        self.assertEqual(panel(masks, [1, 2], 4), (0, 1, 2, 3))

    def test_odd_cycle(self):
        rows = {("q", i): ({i: 1, (i + 1) % 5: 1}, 1) for i in range(5)}
        cuts = reduce(rows, dict.fromkeys(range(5), 0.5), 123)
        self.assertTrue(cuts)
        self.assertTrue(
            all(b == 3 and a == dict.fromkeys(range(5), 1) for a, b in cuts.values())
        )


if __name__ == "__main__":
    unittest.main()
