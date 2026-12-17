"""Small algebra, split-proof, scheduling and differential rank checks."""

import itertools
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from cursors_cover_triples import nullity
from repairs_dual_collect import compress
from repairs_dual_exchange import labels, rank
from repairs_dual_family import geometry, margins, score, shortlist
from repairs_dual_history import cheap, rankings, temporal
from repairs_dual_leaf import leaves, value
from scipy.sparse import csr_matrix


class Checks(unittest.TestCase):
    def test_exact_factor(self):
        rng = np.random.default_rng(413)
        origin = rng.integers(0, 4, (10, 6))
        sites = [0, 3, 4, 5]
        A = csr_matrix(rng.integers(0, 4, (20, 6)))
        B = rng.integers(2, 30, 20)
        d, m = margins(A, B, origin, sites)
        Q = geometry(d, m)
        rows = (d[:, :, None] - m[:, None, :]).reshape(len(B), -1)
        np.testing.assert_allclose(Q @ Q.T, rows @ rows.T, atol=1e-8)
        hits, x, *_ = score(A, B, origin, sites)
        np.testing.assert_array_equal(hits, A @ x.T < B[:, None])

    def test_double_fee(self):
        A = csr_matrix([[0, 2], [1, 1]])
        B = np.array([2, 4])
        origin = np.array([[0, 1], [1, 0]])
        hits, x, *_ = score(A, B, origin, [0, 1])
        self.assertEqual(len(x), 3)
        self.assertEqual(hits[0].sum(), 1)
        self.assertTrue(hits[1].all())

    def test_preserve_cheap(self):
        hits = np.array([[0, 0], [1, 0], [1, 0], [0, 1], [1, 1]] * 6, bool)
        g = np.arange(1, 1 + len(hits), dtype=float)
        M = np.ones((len(hits), 4))
        keep, n = shortlist(hits, g, 4)
        self.assertEqual(n, 4)
        np.testing.assert_array_equal(
            cheap(M, hits, g, 4), keep[cheap(M[keep], hits[keep], g[keep], 4)]
        )

    def test_compress(self):
        # Same response on all varying columns, but the second row costs less at the LP.
        code = np.array([[1, 0], [1, 1], [1, 0], [5, 1]], np.int16)
        items = np.array([[0, 1, 2, 2], [1, 2, 2, 2], [0, 1, 3, 1], [1, 2, 2, 0]])
        ids = compress(code, 5, items, np.array([2.0, 3.0, 1.0, 0.0]))
        np.testing.assert_array_equal(ids, [1])

    def test_leaves(self):
        tree = [1, 1, [[0, 5]], [0, 0, [[1, 2]], [[2, 4]]]]
        parts = list(leaves(tree, 2, 2))
        for point in itertools.product(range(3), repeat=2):
            matches = sum(
                bool((lo <= point).all() and (hi >= point).all())
                for path, lo, hi, *_ in parts
            )
            self.assertEqual(matches, 1)
        with self.assertRaises(ValueError):
            list(leaves([0, 2, [], []], 2, 2))

    def test_exact_payment(self):
        A = csr_matrix([[1, 1, -1], [0, 1, 1]])
        B = np.array([3, 5], np.int64)
        ids = np.array([0, 1], int)
        cost = np.array([11, 11, 0], np.int64)
        lo = np.array([0, 2, 1])
        hi = np.array([4, 3, 4])
        for a, b in itertools.product([1, 5, 12, 16], repeat=2):
            w = np.array([a, b])
            brute = min(
                int(7 + cost @ x + w @ (B - A @ x))
                for x in itertools.product(
                    *(range(v, t + 1) for v, t in zip(lo, hi, strict=True))
                )
            )
            self.assertEqual(value(A, B, ids, w, 7, cost, lo, hi), brute)
        with self.assertRaises(ValueError):
            value(A, B, ids, np.array([2**61, 1]), 7, cost, lo, hi)

    def test_history(self):
        rng = np.random.default_rng(62)
        A = csr_matrix(rng.integers(0, 2, (28, 7)))
        B = rng.integers(0, 4, 28)
        xs = rng.random((3, 7))
        hist = (xs[:2], [(xs, ["", "L", "LL"])])
        Q, activity = temporal(A, B, hist)
        np.testing.assert_allclose(
            activity, np.exp(np.clip(B[:, None] - A @ xs.T, -8, 2)).mean(1)
        )
        np.testing.assert_allclose(Q[:, -3], 0)
        hits = A @ xs.T < B[:, None]
        out = rankings(A, B, hist, hits, 8, np.eye(7))
        for ids in out.values():
            self.assertEqual(len(set(ids)), 8)

    def test_nullity(self):
        rng = np.random.default_rng(142)
        raw = rng.integers(0, 2, (15, 298), dtype=np.uint8)
        parts = [(0,), (1,), (2,), (2, 3, 4), (1, 5, 6), (6, 7, 8, 10)]
        w = labels(raw, parts)
        ids = np.array(list(itertools.combinations(range(len(parts)), 3)))
        with tempfile.TemporaryDirectory() as tmp:
            so = Path(tmp) / "rank.so"
            subprocess.run(
                [
                    "c++",
                    "-std=c++20",
                    "-fPIC",
                    "-shared",
                    str(Path(__file__).with_name("turns_triple_rank.cpp")),
                    "-o",
                    str(so),
                ],
                check=True,
            )
            out = rank(so, w, ids)
            expected = [
                nullity(
                    [
                        sum(1 << (298 * j + int(v)) for j, v in enumerate(row))
                        for row in w[idx].T
                    ]
                )
                for idx in ids
            ]
            np.testing.assert_array_equal(out, expected)
            with self.assertRaises(ValueError):
                rank(so, w, [[0, 1, len(parts)]])


if __name__ == "__main__":
    unittest.main()
