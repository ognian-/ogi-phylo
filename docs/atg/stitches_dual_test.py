"""Small algebra, mask, ranking and differential checks for new projection discovery."""

import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from cursors_cover_triples import nullity
from scipy.sparse import csr_matrix
from stitches_dual_basis import choose, edits
from stitches_dual_cover import choose as greedy
from stitches_dual_rank import policies, temporal_reweight
from stitches_dual_scan import pair
from stitches_dual_verify import pair_receipt


class Controls(unittest.TestCase):
    def test_domain(self):
        k = tuple(range(32))
        rows = set(edits(k, [0], [32, 33], [32, 33, 34], "deep"))
        self.assertIn(tuple(range(1, 32)) + (34,), rows)
        self.assertNotIn(tuple(range(1, 32)) + (33, 34), rows)
        self.assertTrue(all(tuple(sorted(set(x))) == x and len(x) <= 32 for x in rows))
        self.assertIn(
            tuple(range(1, 30)) + (32, 33),
            set(edits(tuple(range(30)), [0], [32, 33], [], "signed")),
        )

    def test_select_tight(self):
        k = [(0,), (1,), (2,)]
        terms = np.array([[0, 1, 1], [1, 2, 1]])
        x = np.array([[2, 1, 3]])
        ids = choose(k, np.ones(3, int), x, x[0], terms, 0)
        np.testing.assert_array_equal(ids, [[0, 1]])

    def test_compress(self):
        q = np.array([[0, 1, 0], [0, 1, 0], [1, 0, 0], [1, 0, 0], [0, 0, 0]])
        e = np.array([[0, 1, 1], [2, 3, 1], [0, 3, 2], [0, 4, 1]])
        ans, hits, _ = greedy(q, e, np.ones(5))
        self.assertTrue(hits.all())
        self.assertEqual(len(ans), 1)
        self.assertEqual(ans[0, 2], 2)

    def test_wire(self):
        source = "topology_certify S hybrid_rows=1 end=1\ntopology_certify_hybrid S ordinal=0 kind=g index=1 n=1 d=1 terms=0:1\ntopology_certify_end S done\n"
        out = pair_receipt(source, [(2, 3, 4)])
        self.assertIn("hybrid_rows=2", out)
        self.assertIn("ordinal=1 kind=g", out)
        self.assertIn("ordinal=0 kind=r index=2 n=0 d=1 terms=3:4", out)
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            pair_receipt(source, [(2, 4, 3)])

    def test_pressure(self):
        rng = np.random.default_rng(540)
        A = csr_matrix(rng.integers(0, 2, (38, 7)))
        B = rng.integers(0, 5, len(A.indptr) - 1)
        X = rng.random((8, 7))
        hist = (X, [(X[:4], ["", "L", "LL", "R"])])
        self.assertFalse(
            np.allclose(
                temporal_reweight(A, B, hist), temporal_reweight(A, B, hist, True)
            )
        )
        for ids in policies(A, B, X, hist, np.eye(7), 8).values():
            self.assertEqual(len(set(ids)), 8)

    def test_nullity(self):
        rng = np.random.default_rng(228)
        keys = [(i,) for i in range(13)]
        raw = rng.integers(0, 4, (667, 298), dtype=np.uint8)
        raw[5] = raw[4]
        q = np.zeros((len(keys), 3), np.int64)
        with tempfile.TemporaryDirectory() as d:
            so = Path(d) / "pairs.so"
            subprocess.run(
                [
                    "c++",
                    "-std=c++20",
                    "-O2",
                    "-fPIC",
                    "-shared",
                    str(Path(__file__).with_name("stitches_dual_pairs.cpp")),
                    "-o",
                    str(so),
                ],
                check=True,
            )
            out, stats = pair(so, raw, keys, q, len(keys), 1, 100)
            expect = {
                (i, j): nullity(
                    [
                        (1 << int(u)) + (1 << (4 + int(v)))
                        for u, v in zip(raw[i], raw[j], strict=True)
                    ]
                )
                for i in range(13)
                for j in range(i + 1, 13)
            }
            self.assertEqual(
                {(i, j): r for i, j, r, t in out},
                {k: v for k, v in expect.items() if v > 0},
            )
            self.assertEqual(stats[0], 78)
            with self.assertRaises(ValueError):
                pair(so, raw, keys, q, len(keys), 1, 1)


if __name__ == "__main__":
    unittest.main()
