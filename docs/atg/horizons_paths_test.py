"""Small fixed-data tests for path extraction, release masks and recovered inequality labels."""

import ctypes
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from horizons_paths import Bank, claim, native
from horizons_paths_audit import check, raw_sets
from horizons_paths_direct import packs
from horizons_paths_masks import graphs, obligations, solve
from horizons_paths_subset import fit, quotas


class TestPaths(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        lib = Path(cls.tmp.name) / "paths.so"
        src = Path(__file__).with_name("horizons_paths_direct.cpp")
        subprocess.run(
            ["g++", "-std=c++20", "-O2", "-fPIC", "-shared", str(src), "-o", str(lib)],
            check=True,
        )
        cls.lib = ctypes.CDLL(str(lib))

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def setUp(self):
        b = Bank.__new__(Bank)
        self.bank = b
        # Three disjoint pairs, with an independent duplicated support.
        b.raw = np.zeros((667, 298), np.uint8)
        b.raw[0, :6] = [0, 0, 1, 1, 2, 2]
        b.raw[1, :6] = [0, 1, 0, 1, 0, 1]
        b.raw[2] = b.raw[0]
        b.rows = [(1, i, (i,), 0) for i in range(3)]
        b.lookup = {(1, i): i for i in range(3)}
        b.lib = self.lib
        I, P = ctypes.c_int, ctypes.c_void_p
        b.lib.prepare.argtypes = [P, I, P, P]
        b.lib.prepare.restype = P
        b.lib.release.argtypes = [P]
        b.lib.release.restype = None
        b.lib.minimize.argtypes = [P, I, P, I, P, P, P, P]
        offsets = np.arange(4, dtype=np.int32)
        ids = np.arange(3, dtype=np.int32)
        b.handle = b.lib.prepare(
            b.raw.ctypes.data, 3, offsets.ctypes.data, ids.ctypes.data
        )
        self.assertTrue(b.handle)
        self.paths = [[0, 1], [2, 3], [4, 5]]
        self.row = claim(b.rows, b.raw, [0], 0, 0, 1, self.paths)
        self.row["terms"] = list(map(list, self.row["terms"]))

    def tearDown(self):
        self.bank.close()

    def test_extract(self):
        b = self.bank
        v, _, lost = b.minimal(self.paths, [0, 1, 2])
        self.assertEqual(v, [0])
        self.assertEqual(lost, [[0] * 3])
        self.assertEqual(b.minimal(self.paths, [1])[0], [])
        self.assertEqual(b.minimal(self.paths, [2])[0], [2])
        self.assertEqual(
            native(self.row, 77),
            "topology_certify_hybrid S ordinal=77 kind=p index=2 n=0 d=1 terms=1:1,2:1,4:3,6:5\n",
        )
        hit, visited, failed = packs(b, [0], [1], [3], {1: self.paths}, 10)
        self.assertEqual((visited, failed), (3, 0))
        self.assertEqual(sorted(hit[1]), self.paths)
        self.assertFalse(packs(b, [1], [1], [3], {1: self.paths}, 10)[0])
        self.assertEqual(packs(b, [0], [1], [3], {1: self.paths}, 1)[2], 1)

    def test_bad_path(self):
        b = self.bank
        with self.assertRaises(ValueError):
            b.minimal([[0, 1], [1, 2]], [0])
        with self.assertRaises(ValueError):
            b.minimal([[0, 1], [2, 298]], [0])
        with self.assertRaises(ValueError):
            b.minimal(self.paths, [3])
        with self.assertRaises(ValueError):
            packs(b, [0], [1], [3], {1: [[0, 2]]}, 5)
        with self.assertRaises(ValueError):
            claim(b.rows, b.raw, [0], 0, 0, 1, [[0, 2], [3, 4]])

    def test_audit(self):
        raw = self.bank.raw
        links = raw_sets(raw)
        self.assertEqual(check(raw, {}, links, self.row), (1, 3, 2))
        good = {**self.row, "masks": [3]}
        self.assertEqual(check(raw, {}, links, good), (1, 3, 2))
        with self.assertRaisesRegex(ValueError, "unproved separation"):
            check(raw, {}, links, {**self.row, "masks": [1], "terms": [[0, 1], [1, 1]]})
        with self.assertRaisesRegex(ValueError, "prices"):
            check(raw, {}, links, {**self.row, "rhs": 3})

    def test_subsets(self):
        need = quotas(self.bank, self.row)
        self.assertEqual(need.tolist(), [0, 2])
        self.assertEqual(fit(need, 1, [1]).tolist(), [2])
        g = graphs(self.bank, self.row)
        self.assertEqual(g.tolist(), [[6, 5, 3], [0, 0, 0]])
        masks, optimal, n = solve(g, 2, np.ones(1))
        self.assertTrue(optimal)
        self.assertEqual(min(masks[0].bit_count(), 2), 2)
        self.assertEqual(n, 3)
        # One failed color costs one, both failures together can cost three.
        self.assertEqual(
            fit(np.array([0, 1, 1, 3]), 2, np.array([1.0, 2.0])).tolist(), [2, 1]
        )

    def test_alternative_separation(self):
        # The edge 0--2 fails only when both premises fail.
        graph = np.array([[6, 5, 3], [4, 4, 3], [6, 1, 1], [0, 0, 0]], np.uint32)
        self.assertEqual(sorted(obligations(graph)), [(1, 1, 0), (2, 2, 1), (3, 2, 0)])
        masks, ok, n = solve(graph, 2, np.ones(2))
        self.assertTrue(ok)
        self.assertEqual(n, 3)
        self.assertEqual(sum(m.bit_count() for m in masks), 2)
        self.assertTrue((masks[0] | masks[1]) & 5)


if __name__ == "__main__":
    unittest.main()
