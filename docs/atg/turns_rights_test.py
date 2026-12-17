"""Small exact controls for the schedule and the changed-path chart."""

import unittest
from functools import cache

import numpy as np

from cursors_rights_bridge import target_edges
from cursors_rights_relax import collapse
from cursors_rights_test import tree
from preserve_signal_quotient import language
from turns_rights import choose
from turns_rights_chart import WitnessChart, lift


class TurnTests(unittest.TestCase):
    def test_choice(self):
        for m in ["race", "gain"]:
            self.assertEqual([choose(m, i, [9, 8], [6, 1]) for i in [0, 1]], [0, 1])
        self.assertEqual(choose("race", 2, [9, 8], [6, 1]), 1)
        self.assertEqual(choose("gain", 2, [9, 8], [6, 1]), 0)
        self.assertEqual(choose("gain", 3, [3, 1], [9, 9]), 0)
        self.assertEqual(choose("0110", 2, [4, 7], [0, 0]), 1)
        self.assertEqual(choose("race", 3, [3, 3], [0, 2]), 0)

    def test_exact_uses_single_witness(self):
        # The two derived clades are cherries in different physical donors.
        # Their union is accessible only when one endpoint changes label.
        bits = [6, 40]
        rev = {
            1 << i: np.array([int((1 << i) & q != 0) for q in bits]) for i in range(6)
        }
        msg = {t: np.column_stack((x, 1 - x))[None] for t, x in rev.items()}
        weights = np.array([1, 3])
        a = tree(b"A", 1, 8)
        b = tree(b"B", 2, 16)

        @cache
        def exact(node):
            return (
                msg[node][0]
                if isinstance(node, int)
                else lift(sum(exact(child) for child in node))
            )

        chart = WitnessChart(msg, weights, 8)
        seen = set()
        for delta in [a, b, set(), tree(b"C", 1, 8)]:
            seen.update(delta)
            target, r = chart.advance(delta)
            cold, k = WitnessChart(msg, weights, 8).advance(seen)
            envelope = language(collapse(seen))
            self.assertEqual(target, cold)
            self.assertEqual(k["price"], r["price"])
            self.assertEqual(
                r["price"], min(exact(t)[:, 0] @ weights for t in envelope)
            )
            self.assertIn(target, envelope)
            if delta not in (a, b):
                self.assertEqual(r["updated"], 0)
        self.assertEqual(r["price"], 4)
        self.assertNotIn(target, language(seen))
        self.assertEqual(len(target_edges(seen, target) - seen), 1)

    def test_beam_counts_fixed_root(self):
        msg = {1: np.array([[[1, 0]]]), 2: np.array([[[1, 0]]])}
        v = (b"A", (1, 2))
        edges = {(None, 3, v), (v, 1, 1), (v, 2, 2)}
        _, stats = WitnessChart(msg, np.array([7]), 1).advance(edges)
        self.assertEqual(stats["price"], 7)
        with self.assertRaises(ValueError):
            WitnessChart(msg, np.array([7]), 0)


if __name__ == "__main__":
    unittest.main()
