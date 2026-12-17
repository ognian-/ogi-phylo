"""Cross-check physical projections against exact four-state Sankoff scores."""

import unittest
from functools import reduce
from unittest.mock import patch

import repairs_rights as old
from futures_hold_grade import path
from futures_race_profile import DNA, profile, tip_tree
from futures_tail_paths import neighbors, packed, survey
from phase_tie_repair import rooted


class Lookahead(unittest.TestCase):
    def test_exact_costs(self):
        x = {
            "reference": "ACGT",
            "leaves": {
                "a": "GAAA",
                "b": "TGCG",
                "c": "ACCC",
                "d": "CTGT",
                "e": "AGGG",
                "f": "TTTT",
            },
        }
        trees = [
            (("a", "b"), (("c", "d"), ("e", "f"))),
            ("a", ("b", ("c", ("d", ("e", "f"))))),
        ]
        g = DNA(x)
        rate = packed(x)
        for t in trees:
            for v in [t, *neighbors(t)]:
                obs = profile(g, tip_tree(g, v), rate(v))
                lookup = [rate(s) for s in neighbors(v)]
                self.assertEqual(len(lookup), 8)
                self.assertEqual(min(rate(v), *lookup), rate(v) - obs["top"])
            totals = path(t, rate)
            s = survey(t, rate)
            self.assertEqual(totals, sorted(totals, reverse=True))
            self.assertEqual(totals[-1], s["greedy4"])
            self.assertEqual(s["pairs"], 64)
            self.assertLessEqual(s["pair"], s["greedy2"])

    def test_ua_and_labels(self):
        x = {"reference": "CCCC", "leaves": {"a": "AAAA", "b": "AAAA", "c": "AAAA"}}
        t = (("a", "b"), "c")
        self.assertEqual(packed(x)(t), 4)
        self.assertEqual(path(t, packed(x)), [4] * 5)

    def test_held_trajectories(self):
        with patch.object(old, "SEED", 7719465):
            for m in (False, True):
                x = old.inputs("test-024", m)
                # The generator returns a forest of binary clades.
                t = rooted(reduce(lambda a, b: (a, b), old.ft.tree(x, 0, 85)))
                p = packed(x)
                signed = profile(DNA(x), tip_tree(DNA(x), t), p(t))
                self.assertEqual(path(t, p)[1], p(t) - signed["top"])


if __name__ == "__main__":
    unittest.main()
