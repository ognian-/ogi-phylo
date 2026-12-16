"""Portable checks of the finite-bank and two-character arguments."""

import unittest
from itertools import product
from pathlib import Path

import numpy as np
from construct_points_check import price
from construct_records_bank import Bank
from resume_records import tab
from resume_records_int import exact_score
from resume_records_pairs import cycles
from scipy.sparse import csr_matrix


class FiniteBankTest(unittest.TestCase):
    def test_signed_assignments(self):
        bank = Bank(2, 7, csr_matrix([[1, 1, -1], [0, 0, 1]]), np.array([2, 1]), {})
        self.assertEqual(exact_score(bank, [1, 2, 1]), 10)
        with self.assertRaises(ValueError):
            exact_score(bank, [1, 2, 2])
        with self.assertRaises(ValueError):
            exact_score(bank, [3, 1, -1])

    def test_reference_corner(self):
        self.assertEqual(cycles((2, 3)), 0)
        self.assertEqual(cycles((3, 3)), 1)
        self.assertEqual(cycles((3, 3, 12, 12)), 2)
        self.assertEqual(cycles((15,) * 4), 9)

    def test_weighted_pair_formula(self):
        cache = {}
        # Include disjoint cycles, a connected rectangle and a subset with a pendant state.
        for words in ((3, 3, 12, 12), (7, 7), (3, 3, 1), (15, 15)):
            profiles = [
                (i, j)
                for i, row in enumerate(words)
                for j in range(4)
                if (row >> j) & 1 and (i or j)
            ]
            obs = [{1: 1 << i, 2: 1 << j} for i, j in profiles]
            while len(obs) < 4:
                obs.append(obs[-1])
            for w, u in product((1, 2), repeat=2):
                k = ("q", (tuple(range(len(obs))), ((1, w), (2, u))))
                self.assertEqual(
                    price(k, obs, [1, 1], cache)[1], cycles(words) * min(w, u)
                )

    def test_prior_cap_targets(self):
        path = Path(__file__).with_name("resume_records_int.tsv")
        study = tab(path.read_bytes())
        self.assertEqual(
            [(r["case"], r["bank"], r["integer"]) for r in study],
            [
                ("d3", "expanded", "7935"),
                ("d4", "combined", "11043"),
                ("d4", "expanded", "11043"),
            ],
        )
        self.assertTrue(
            all(int(r["integer"]) < int(r["old_assignment"]) for r in study)
        )


if __name__ == "__main__":
    unittest.main()
