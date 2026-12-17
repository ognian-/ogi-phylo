"""Small exact checks for the new derivation pricing and matched forecasts."""

import unittest
from itertools import product

import numpy as np
from bundles_probe import compressed, marked
from bundles_probe_gate import gate
from preserve_signal import contrast
from preserve_signal_delta import Delta
from preserve_signal_identity import named
from preserve_signal_quotient import language, prices, sequence_key


def tree(shape, root_state):
    edges = set()

    def visit(t):
        if isinstance(t, int):
            return t, t
        children = [visit(u) for u in t]
        bits = tuple(sorted(k for k, _ in children))
        key = (root_state if t == shape else b"a", bits)
        for k, v in children:
            edges.add((key, k, v))
        return sum(bits), key

    mask, top = visit(shape)
    edges.add((None, mask, top))
    return edges


class TestSignal(unittest.TestCase):
    def setUp(self):
        x = {
            "reference": "AACA",
            "leaves": {
                k: s
                for k, s in zip(
                    "abcdef",
                    ["CGCA", "AGCC", "CAAA", "AGAC", "CGCA", "AAAC"],
                    strict=True,
                )
            },
        }
        _, self.tips, self.weights = compressed(x)
        arms = (((1, 2), 4), ((1, 4), 2), ((2, 4), 1))
        tails = (((8, 16), 32), ((8, 32), 16), ((16, 32), 8))
        self.variants = [tree((a, b), b"a") for a, b in product(arms, tails)]

    def test_compare_full(self):
        for a, b in product(self.variants, repeat=2):
            d = Delta(a, b)
            prices, masks = marked(self.tips, self.weights, [a, b])
            self.assertEqual((d.total, d.mixed), gate([a, b])[:2])
            self.assertEqual(
                sorted(d.prices(self.tips, self.weights)), sorted(prices[masks == 3])
            )
            self.assertTrue(all(k is not None or mask == 3 for k, mask in d.priced))

    def test_duplicate_and_disjoint(self):
        a = self.variants[0]
        for b in (a, tree((((1, 4), 2), ((8, 32), 16)), b"b")):
            d = Delta(a, b)
            self.assertEqual(d.mixed, 0)
            self.assertEqual(d.prices({}, self.weights).size, 0)
            self.assertEqual(d.priced, {})

    def test_old_class_reused(self):
        a, b = self.variants[0], self.variants[-1]
        d = Delta(a, b)
        self.assertEqual(d.mixed, 2)
        self.assertEqual(d.total, 4)
        self.assertEqual(Delta(a | b, b).mixed, 0)

    def test_labels_preserved_only_for_production(self):
        a = self.variants[0]
        b = tree((((1, 2), 4), ((8, 16), 32)), b"b")
        d = Delta(a, b)
        self.assertEqual(d.total, 2)
        self.assertEqual(d.count[None], {1: 1, 2: 1})
        clades = {}
        self.assertEqual(named(a, clades), named(b, clades))
        self.assertEqual(len(language(a | b)), 1)
        expanded = a | self.variants[-1]
        self.assertEqual(len(named(expanded, clades)), 4)
        self.assertEqual(len(language(expanded)), 4)

    def test_aliases_price_full_topology(self):
        aliases = {1: 1, 2: 2, 4: 4, 8: 8, 16: 1, 32: 32}
        for g in self.variants:
            t = next(iter(language(g)))
            k = sequence_key(t, aliases)
            self.assertEqual(
                prices([k], self.tips, self.weights),
                marked(self.tips, self.weights, [g])[0].tolist(),
            )
        self.assertEqual(
            sequence_key(((1, 2), 16), aliases), sequence_key((1, (16, 2)), aliases)
        )
        self.assertNotEqual(
            sequence_key(((1, 2), 16), aliases), sequence_key(((1, 16), 2), aliases)
        )

    def test_pair_centering(self):
        x = np.array([[7, 2], [9, 8], [6, 2], [4, 2]], float)
        z = contrast(x)
        np.testing.assert_array_equal(z[1::2] - z[::2], x[1::2] - x[::2])
        np.testing.assert_array_equal(z[1::2] + z[::2], 0)


if __name__ == "__main__":
    unittest.main()
