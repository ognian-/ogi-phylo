"""Brute-force controls for compensating diagrams, donor unions and rooted SPR."""

import subprocess
import tempfile
import unittest
from itertools import combinations, product
from pathlib import Path

import numpy as np

from active_shared import Weighted, solve
from active_shared_cover import bracket
from active_shared_expand import closure
from active_shared_run import literal_union
from active_shared_spr import binary, enumerate_spr, extract, pack, regraft, score
from memory_shared_blocks import Oracle
from reach_policy_test import example


class WeightedTest(unittest.TestCase):
    def test_translation_and_gap(self):
        w = Weighted()
        a, u = w.node(1, [(9, 0), (13, 0)])
        b, v = w.node(1, [(19, 0), (23, 0)])
        self.assertEqual((a, b, u), (9, 19, v))
        c, x = w.node(1, [(2, 0), (1, 0)])
        self.assertEqual(w.gap(u, x), 4)
        self.assertEqual(w.gap(x, u), 1)
        d, y = w.add(u, x)
        self.assertEqual((a + c + d, w.gap(u, y)), (11, 0))

    def test_donors(self):
        old = np.array([[4, 4, 1], [9, 0, 0], [6, 0, 0]])
        ds = [np.array([4, 1, 6]), np.array([3, 5, 4])]
        out = literal_union(old, ds, np.arange(3), np.arange(3)[:, None], 11)
        np.testing.assert_array_equal(out, [[3, 1, 1], [1, 0, 0], [4, 1, 2]])

    def test_bounds(self):
        rng = np.random.default_rng(411)
        v = rng.integers(1, 8, size=(8, 7))
        p = np.array([min(v[i] + v[j]) for i, j in combinations(range(8), 2)])
        for k in (3, 4):
            q = np.array(list(combinations(range(8), k)))
            lower, bound, upper = bracket(q, 0, v, p)
            brute = v[q].sum(axis=1).min(axis=1)
            np.testing.assert_array_equal(brute, upper)
            self.assertTrue(np.all(lower <= bound) and np.all(bound <= upper))

    def test_exhaustive(self):
        rng = np.random.default_rng(303)
        obs = (1 << rng.integers(0, 4, size=(7, 8))).astype(np.uint8)
        tips = {bytes([65 + i]): obs[i] for i in range(6)}
        for mode in ("paired", "duplicate", "full", "projected"):
            g = example(mode)
            g.reference = bytes(b"ACGT"[int(x).bit_length() - 1] for x in obs[-1])
            if mode == "projected":
                g = closure(g)
            # Oracle.__init__ loads its independent C++ block solver even
            # though the product query itself uses only the physical CSR.
            o = Oracle(self.block, g, obs[-1], tips, np.arange(8))
            m = solve(o, 0)
            trees = [
                extract(o, np.array(x))
                for x in product(*(range(d) for d in np.diff(o.slot)))
            ]
            allcost = np.array([score(t, obs) for t in trees])
            f = allcost.sum(axis=1)
            self.assertEqual(m.full, int(f.min()))
            for k in (1, 2, 3, 4):
                for cols in combinations(range(8), k):
                    block = allcost[:, cols].sum(axis=1)
                    x, y, z = m.query(cols)
                    self.assertEqual(x, int(block.min()))
                    self.assertEqual(m.full + y, int(f[block == x].min()))
                    self.assertEqual(x + z, int(block[f == m.full].min()))
                    _, b = m.total([m.terms[i] for i in cols])
                    a = score(extract(o, m.trace(m.root, b)), obs)
                    self.assertEqual(int(a.sum()), m.full + y)
                    self.assertEqual(int(a[list(cols)].sum()), x)

    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        for tag, name in (
            ("spr", "active_shared_spr"),
            ("block", "memory_shared_blocks"),
        ):
            lib = Path(tmp.name) / f"{tag}.so"
            source = Path(__file__).with_name(f"{name}.cpp")
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-O2",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-shared",
                    "-fPIC",
                    str(source),
                    "-o",
                    str(lib),
                ],
                check=True,
            )
            setattr(cls, tag, lib)

    def test_every_regraft(self):
        rng = np.random.default_rng(781)
        t = ((0, (1, 2)), ((3, 4), (5, (6, 7))))
        for width in (1, 17, 64, 131):
            obs = (1 << rng.integers(0, 4, size=(9, width))).astype(np.uint8)
            costs = score(t, obs)
            packed, _ = pack(obs)
            nodes, moves = enumerate_spr(self.spr, t, packed)
            for i, j in zip(*np.where(moves < np.iinfo(np.int32).max), strict=True):
                x = regraft(t, nodes[i], nodes[j])
                self.assertEqual(int(score(x, obs).sum() - costs.sum()), moves[i, j])

    def test_refine(self):
        obs = np.array([[1], [1], [2], [2], [1]], dtype=np.uint8)
        t = (0, 1, 2, 3)
        self.assertLessEqual(score(binary(t), obs)[0], score(t, obs)[0])


if __name__ == "__main__":
    unittest.main()
