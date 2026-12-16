"""Small exact checks for partition pricing, occurrence ceilings and parity."""

import unittest
from itertools import product

import numpy as np
import reach_records as rr
from reach_records_cap import cost, limit
from scipy.sparse import csr_matrix


class Prices(unittest.TestCase):
    def test_growth(self):
        codes = list(zip(*product((0, 1), repeat=3), strict=True))
        self.assertEqual(rr.debit(codes, (0, 1, 2)), 4)
        self.assertEqual(rr.debit(codes, (0, 1)), 1)
        with self.assertRaises(ValueError):
            rr.debit(codes, (0, 0))

    def test_reference(self):
        codes = rr.columns([{1: 2}, {2: 8}, {1: 2, 2: 8}], [1, 1])
        self.assertEqual(rr.debit(codes, (0, 1)), 1)

    def test_ceilings(self):
        self.assertEqual([limit(k, 9) for k in range(1, 5)], [0, 3, 4, 4])
        self.assertEqual(limit(2, 10), 4)
        children = [[], [], [], [], [0, 1], [2, 3], [4, 5]]
        self.assertEqual(cost(children, 6, [0, 0, 1, 1], 0), 1)
        self.assertEqual(cost(children, 6, [0, 1, 1, 0], 0), 2)

    def test_triangle(self):
        a = csr_matrix([[1, 1, 0], [1, 0, 1], [0, 1, 1]])
        bank = rr.banks.Bank(3, 0, a, np.ones(3, dtype=np.int64), {})
        half = np.full(3, 0.5)
        ids = rr.parity(bank, half, half)
        row, target = rr.rounded(bank, ids)
        self.assertEqual((row, target), ({0: 1, 1: 1, 2: 1}, 2))
        for assignment in product((0, 1, 2), repeat=3):
            if (a @ assignment >= 1).all():
                self.assertGreaterEqual(sum(assignment), target)
        with self.assertRaises(ValueError):
            rr.rounded(bank, [0, 0, 1])

    def test_negative_sign(self):
        a = csr_matrix([[1, -1], [1, -2]])
        bank = rr.banks.Bank(1, 0, a, np.array([1, 2]), {})
        self.assertEqual(rr.rounded(bank, [0, 1]), ({0: 1, 1: -1}, 2))


if __name__ == "__main__":
    unittest.main()
