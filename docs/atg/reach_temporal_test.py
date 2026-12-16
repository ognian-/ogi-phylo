"""Small independent checks on neutral branching and conditional state masks."""

import tempfile
import unittest
from itertools import product
from pathlib import Path
from typing import ClassVar
from unittest.mock import patch

from construct_spectral_graph import Landscape
from frontier_actions import digest
from phase_refine import neighbors
from phase_tie_repair import materialize
from reach_temporal import enumerate_case
from reach_temporal_alias import escape_features, preference
from reach_temporal_exterior import exposure
from reach_temporal_symmetry import colored, orbit, relabelings
from reach_temporal_validate import Check, audit_case, clash, fuse, unique


class ReachTemporal(unittest.TestCase):
    data: ClassVar[dict] = {
        "reference": "AAAAAA",
        "leaves": {
            "a": "CAACAA",
            "b": "CCACCC",
            "c": "ACACCC",
            "d": "AAACCA",
            "e": "AAACAC",
            "f": "ACCCCC",
        },
    }
    t = (("a", "b"), (("c", "d"), ("e", "f")))

    def test_conflict(self):
        for a, b in product([1, 2, 3], repeat=2):
            x = (a & 1, a >> 1)
            y = (b & 1, b >> 1)
            ref, alt, cost = fuse(x, y, 1)
            expected = (a & b) or (a | b)
            self.assertEqual(ref + 2 * alt, expected)
            self.assertEqual(cost, int(not (a & b)))
            self.assertEqual(clash(x, y), cost)

    def test_ua_and_both_contact_sides(self):
        data = {"reference": "AA", "leaves": {"a": "AC", "b": "CC", "c": "CA"}}
        c = Check(data)
        t = (("a", "b"), "c")
        self.assertEqual(c.boundary(t, 3), ((1, 3), (3, 1)))
        self.assertEqual(c.quote(t), c.four(t))
        self.assertEqual(c.quote(t), 3)

    def test_branch_and_stop(self):
        with (
            tempfile.TemporaryDirectory() as tmp,
            patch("frontier_trials.data", return_value=self.data),
        ):
            root = Path(tmp)
            lit = root / "witness.pb"
            score = materialize(self.data, self.t, lit)
            spec = {
                "snapshot": str(root),
                "literal": digest(lit),
                "case": "small",
                "seed": "tiny",
                "admission": score,
            }
            status, parents, arcs, replies, *_ = enumerate_case((spec, root, False))
            self.assertEqual(status["eligible"], 4)
            self.assertEqual(sorted(r["reply_count"] for r in arcs), [0, 0, 1, 1, 2, 2])
            self.assertEqual(status["paths"], 8)

            def strings(row):
                return {k: str(v) for k, v in row.items()}

            def verify():
                p = unique(map_list(parents), "case", "parent")
                a = unique(map_list(arcs), "case", "parent", "split")
                r = unique(map_list(replies), "case", "parent", "split", "reply_split")
                checked, _ = audit_case(spec, strings(status), p, a, r)
                self.assertEqual(len(checked), 4)
                self.assertFalse(p or a or r)

            def map_list(xs):
                return [strings(z) for z in xs]

            verify()
            arcs[0]["mask_alt"] ^= 1
            with self.assertRaises((ValueError, AssertionError, RuntimeError)):
                verify()

    def test_one_neutral_exposure(self):
        c = Check(self.data)
        direct = {k: gain for k, gain, _ in c.strict(self.t)}
        options = [
            (k, gain)
            for u in neighbors(self.t)
            if c.four(u) == c.four(self.t)
            for k, gain, _ in c.strict(u)
            if k not in direct
        ]
        keys = {k for k, _ in options}
        self.assertTrue(keys)
        r = escape_features(Landscape(self.data), self.t)
        self.assertEqual(r["new_count"], len(keys))
        self.assertEqual(
            r["new_mass"], sum(max(g for k, g in options if k == s) for s in keys)
        )

    def test_reply_overlap(self):
        s = list(exposure([{1, 2}, {2, 3}, set()]))
        self.assertEqual(s[0], (3, 0.5, 1 / 6))
        self.assertEqual(s[-1], (3, 0, 0))

    def test_simultaneous_relabeling(self):
        labels = {"a": "A", "b": "A", "c": "C", "d": "G"}
        t = (("a", "c"), ("b", "d"))
        u = (("a", "d"), ("b", "c"))
        acts = list(relabelings(labels, t))
        self.assertEqual(colored(t, labels), colored(u, labels))
        first, fixed = orbit(acts, [t, u])
        other, moved = orbit(acts, [u, t])
        self.assertEqual(first, other)
        self.assertNotEqual(fixed, moved)
        self.assertNotEqual(first, orbit(acts, [t, t])[0])

    def test_cluster_and_abstention(self):
        def proposal(case, mass, score):
            return {"case": case, "mass": mass, "score": score}

        win = (proposal("a", 2, 3), proposal("a", 1, 5))
        lose = (proposal("b", 2, 5), proposal("b", 1, 3))
        abstain = (proposal("a", 1, 3), proposal("a", 1, 5))
        p = preference("full", [win, win, lose, abstain], "mass", "score")
        self.assertEqual(p["abstain"], 1)
        self.assertEqual(p["ties"], 1)
        self.assertAlmostEqual(p["delta"], -1 / 3)
