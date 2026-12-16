"""Small independent checks on the advisory exchange and bank remapping."""

from itertools import product
from unittest import TestCase

import numpy as np
from memory_parity_exchange import Exchange
from memory_parity_merge import remap


class ActionTest(TestCase):
    def test_equivalent_sites(self):
        # The same observation pattern appears at names 1 and 2. At this
        # point, the cheapest named copy is 2. It can replace an expensive
        # paid copy, or extend a different core.
        codes = [(0, 0, 1, 1), (0, 1, 0, 1), (0, 1, 0, 1), (0, 1, 1, 0)]
        offers = Exchange(codes).near(np.array([0.0, 1.0, 0.0, 0.0, 0.0]), [(0, 1)])
        self.assertIn((0, 2), offers)
        self.assertEqual(offers[(0, 2)], 1)
        self.assertIn((0, 3), offers)
        self.assertNotIn((0, 1), offers)

    def test_last_pair_of_bits(self):
        # A core with 32 columns exercises the two highest bits. Recount
        # every word by direct tuples through extensions and exchanges.
        tips = list(product(range(4), repeat=3))
        codes = [
            tuple((v[0] + a * v[1] + b * v[2] + c * (v[1] % 2)) % 4 for v in tips)
            for a, b, c in product(range(4), range(4), range(2))
        ]
        # Binary columns make demand positive even at width 32.
        codes = [
            tuple(int(t[i // 2] >> (i % 2)) & 1 for t in tips) for i in range(6)
        ] + [tuple(v == 3 for v in code) for code in codes]
        codes[31] = tuple(t[0] for t in tips)
        start = tuple(range(32))
        x = np.zeros(len(codes))
        exchange = Exchange(codes)
        actual = exchange.near(x, [start])
        expected = {}
        for drop in start:
            core = set(start) - {drop}
            for names in exchange.groups.values():
                chosen = names[0]
                sites = tuple(sorted(core | {chosen}))
                states = set(zip(*(codes[i] for i in sites), strict=True))
                demand = len(states) - 1 - sum(max(codes[i]) for i in sites)
                # If the candidate already occurs in the core, the
                # screening step also charges its singleton cost.
                if demand > (max(codes[chosen]) if chosen in core else 0):
                    expected[sites] = demand
        self.assertTrue(expected)
        self.assertEqual(actual, expected)

    def test_remap(self):
        recipe = b"K 2 2 4 1 11 1"
        self.assertEqual(remap(recipe, {4: 9, 11: 2}), b"K 2 2 2 1 9 1")
        with self.assertRaises(ValueError):
            remap(recipe, {4: 2, 11: 2})
