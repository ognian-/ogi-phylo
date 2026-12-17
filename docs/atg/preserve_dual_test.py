"""Small exact checks for retained branch pricing, deletion, and witness rejection."""

import unittest
from fractions import Fraction

import numpy as np
from bundles_integer import UNIT, assess
from construct_records_bank import Bank
from preserve_dual_delete import delete
from preserve_dual_minimum import dual, slack
from preserve_dual_probe import exact
from preserve_dual_shared import assign, mix, reprice, walk
from preserve_dual_summary import count_misses
from scipy.sparse import csr_matrix


class SharedTest(unittest.TestCase):
    def setUp(self):
        self.b = Bank(
            2,
            0,
            csr_matrix([[1, 1], [1, 1]], dtype=np.int64),
            np.array([3, 3], np.int64),
            {},
        )
        self.tree = [0, 1, [[0, UNIT]], [[1, UNIT]]]

    def test_scales(self):
        for kind in ["hard", "uniform", "share", "reverse"]:
            obj, m = reprice(self.b, self.tree, 2, np.array([0, 1]), kind)
            self.assertEqual(len(assess(self.b, 2, obj)), 2)
            self.assertEqual(m["fallback"], 0)
            self.assertTrue(m["weakest"] > 2)

    def test_delete(self):
        obj, m, _ = delete(self.b, self.tree, 2)
        self.assertEqual(m["unique"], 1)
        self.assertEqual(len(assess(self.b, 2, obj)), 2)

    def test_walk(self):
        tree = [0, 1, [0, 0, [[0, UNIT]], [[0, UNIT]]], [[1, UNIT]]]
        runs = list(walk(self.b, tree, 2))
        self.assertEqual(
            [(int(a[0]), int(z[0])) for a, z, _ in runs], [(0, 0), (1, 1), (2, 2)]
        )
        self.assertEqual(assign(tree, [l for a, z, l in runs]), tree)
        with self.assertRaises(ValueError):
            list(walk(self.b, [0, 2, [], []], 2))

    def test_mix(self):
        obj, metadata = mix(
            self.b, 2, {"old": self.tree, "opposite": [0, 1, *self.tree[:1:-1]]}
        )
        self.assertEqual(metadata["unique"], 1)
        self.assertEqual(len(assess(self.b, 2, obj)), 2)

    def test_sign_debit(self):
        lo, hi = np.array([0, 0]), np.array([1, 2])
        self.assertEqual(exact(self.b, 2, [[1, 2 * UNIT]], lo, hi), 3 * UNIT)
        with self.assertRaises(ValueError):
            exact(self.b, 2, [[0, UNIT], [0, 1]], lo, hi)
        with self.assertRaises(ValueError):
            exact(self.b, 2, [[0, UNIT]], lo, hi + 1)

    def test_dual(self):
        self.assertEqual(dual(self.b, {0}, [[0, "1/3"]]), Fraction(1))
        for bad in [
            [[0, 1], [1, 1]],
            [[1, "2"]],
            [[0, 0]],
            [[1, 1], [1, 1]],
            [[-1, 1]],
        ]:
            with self.assertRaises(ValueError):
                dual(self.b, {-1, 0, 1}, bad)

    def test_witness(self):
        b = Bank(2, 622, self.b.rows, np.array([1, 2], np.int64), {})
        self.assertEqual(slack(b, 2, np.array([1, 2], np.int64)).tolist(), [1, -1])
        with self.assertRaises(ValueError):
            slack(b, 1, np.array([1, 2], np.int64))
        hits = count_misses(b, np.array([[1, 0], [1, 1]], np.int64), {"a": [0, 1]})
        self.assertEqual(hits["a"]["excluded"], [1, 0])


if __name__ == "__main__":
    unittest.main()
