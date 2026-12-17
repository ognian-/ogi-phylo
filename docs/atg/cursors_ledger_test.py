"""Small independent checks on the v5/v6 arithmetic shared by both d10 audits."""

import unittest
from itertools import product

from response_proof import projection_pair


class PairCharge(unittest.TestCase):
    def charge(self, width, bonus, *, kind=0, left=(1, 2)):
        # Omit the all-zero word. The reference supplies that missing edge.
        words = [dict(enumerate(t, 1)) for t in product(range(2), repeat=width)][1:]
        weights = [
            (dict.fromkeys(left, 1), 1),
            ({width - 1: 1, width: 1}, 1),
        ]
        rows = [{"ordinal": 0, "kind": kind}, {"ordinal": 1, "kind": 0}]
        return projection_pair(words * 2, bytes(width), weights, rows, [(0, 1)], bonus)

    def test_complete_product(self):
        self.assertEqual(self.charge(4, 9), ({1: 1, 2: 1, 3: 1, 4: 1}, 11))
        with self.assertRaises(ValueError):
            self.charge(4, 10)

    def test_two_components(self):
        self.assertEqual(self.charge(3, 2), ({1: 1, 2: 2, 3: 1}, 4))
        with self.assertRaises(ValueError):
            self.charge(3, 3)

    def test_premises(self):
        with self.assertRaises(ValueError):
            self.charge(4, 1, kind=1)
        with self.assertRaises(ValueError):
            self.charge(4, 1, left=(2, 1))
        with self.assertRaises(ValueError):
            self.charge(4, 0)
