"""Common arrivals can separate choices whose marginal forecasts agree."""

import unittest

import numpy as np
from response_portfolio import choose


class Portfolio(unittest.TestCase):
    def test_complements(self):
        codes = np.array([[0, 1, 2], [3, 4, 5]])
        scores = np.array([[10, 10, 14], [14, 14, 10]])
        choices, gap = choose(codes, scores, np.array([0.5, 0.5]), [0, 1, 2])
        self.assertEqual(choices["independent"], [0, 1])
        self.assertEqual(choices["joint"], [0, 2])
        self.assertEqual(gap, 2)

    def test_avoid_superfluous_branch(self):
        codes = np.array([[0, 1, 1], [2, 3, 3]])
        scores = np.array([[10, 11, 11], [14, 15, 15]])
        choices, gap = choose(codes, scores, np.array([0.25, 0.75]), [0, 2, 1])
        self.assertEqual(choices["independent"], [0, 2])
        self.assertEqual(choices["joint"], [0])
        self.assertEqual(gap, 0)

    def test_uniform_topology(self):
        codes = np.zeros((3, 4), int)
        choices, gap = choose(codes, codes, np.array([0.25, 0.25, 0.5]), [2, 0, 1, 3])
        self.assertTrue(all(v == [2] for v in choices.values()))
        self.assertEqual(gap, 0)
