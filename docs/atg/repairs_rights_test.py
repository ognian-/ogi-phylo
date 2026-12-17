"""Small independent checks for DNA pricing, physical rights and decision credit."""

import unittest
from itertools import product
from pathlib import Path

import numpy as np
from cursors_rights_bridge import target_edges
from cursors_rights_test import tree
from repairs_rights import inputs
from repairs_rights_chart import DNA, Envelope, lifted
from repairs_rights_run import route
from repairs_rights_temporal import decompose, margin


class RepairTests(unittest.TestCase):
    def test_unit_cost(self):
        raw = np.array([[8, 9, 1, 7], [0, 1, 3, 7]], np.int32)
        self.assertEqual(lifted(raw).tolist(), [[2, 2, 1, 2], [0, 1, 1, 1]])

    def test_root_allele_is_fixed(self):
        x = {"leaves": {"a": "G", "b": "G", "c": "G"}, "reference": "T"}
        v = (b"T", (1, 2, 4))
        edges = {(None, 7, v), *((v, t, t) for t in (1, 2, 4))}
        env = Envelope(DNA(x), edges)
        for ctx in (True, False):
            _, r, _ = env.scan(2, ctx)
            self.assertEqual(r["price"], 1)
        with self.assertRaises(ValueError):
            env.scan(0, True)

    def test_all_alleles_against_enumeration(self):
        left, right = (b"A", (1, 2)), (b"G", (4, 8))
        v = (b"T", (3, 12))
        edges = {
            (None, 15, v),
            (v, 3, left),
            (v, 12, right),
            (left, 1, 1),
            (left, 2, 2),
            (right, 4, 4),
            (right, 8, 8),
        }
        for col in ("ACTG", "AGGG", "GGCC", "AAAC", "GGGG"):
            for ref in "ACGT":
                price = min(
                    sum(
                        (
                            ref != i,
                            i != j,
                            i != k,
                            j != col[0],
                            j != col[1],
                            k != col[2],
                            k != col[3],
                        )
                    )
                    for i, j, k in product("ACGT", repeat=3)
                )
                data = DNA(
                    {"reference": ref, "leaves": dict(zip("abcd", col, strict=True))}
                )
                _, current, _ = Envelope(data, edges).scan(2, True)
                self.assertEqual(current["price"], price)
                self.assertEqual(data.verify(edges, price)["exact"], price)

    def test_new_contact(self):
        masks = [6, 40, 40, 40]
        x = {
            "reference": "AAAA",
            "leaves": {
                str(i): "".join("T" if ((1 << i) & q) else "A" for q in masks)
                for i in range(6)
            },
        }
        existing = tree(b"A", 1, 8) | tree(b"B", 2, 16)
        dna = DNA(x)
        chosen, estimate, _ = Envelope(dna, existing).scan(2, True)
        self.assertEqual(estimate["price"], 4)
        self.assertEqual(len(target_edges(existing, chosen) - existing), 1)
        self.assertEqual(dna.verify(existing, 5)["exact"], 4)

    def test_real_four_way_observations(self):
        x = inputs("test-000", True)
        self.assertEqual(DNA(x).alleles, 4)
        for i in [1, 2, 3, 4]:
            self.assertEqual({seq[-i] for seq in x["leaves"].values()}, set("ACGT"))

    def test_clock(self):
        owner = {"checkpoint": "entry", "old": "previous.pb"}
        both = (Path("entry/witness.pb"), Path("previous.pb"))
        self.assertEqual(route("probe", None, owner), (owner, 2, both, "01"))
        self.assertEqual(route("race", None, owner), (owner, 4, both, "race"))
        self.assertEqual(route("keep", None, owner)[2], both[1:])
        self.assertEqual(route("follow", None, owner)[2], ())
        self.assertEqual(route("ordinary", {}, owner), ({}, 4, (), ""))

    def test_delayed_reversal(self):
        values = {
            k: {"price6": s, "price8": t}
            for k, s, t in [
                ("0100", 12, 11),
                ("0101", 12, 10),
                ("0110", 13, 9),
                ("0111", 13, 8),
            ]
        }
        self.assertEqual(margin(values, "price6"), 1)
        self.assertEqual(margin(values, "price8"), -2)
        self.assertEqual(
            decompose(values, "0100"),
            {"score": 11, "third": 2, "fourth": 1, "regret": 3},
        )


if __name__ == "__main__":
    unittest.main()
