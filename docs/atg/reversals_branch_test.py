"""Cross-check fourth-column pruning and the sign assumptions for support."""

import math
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from futures_branch import layer
from futures_branch_test import exhaustive
from reversals_branch import project_exact
from reversals_branch_transfer import Adjacent
from scipy import sparse


class Fourth(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.lib = Path(cls.work.name) / "solver.so"
        subprocess.run(
            [
                "g++",
                "-std=c++20",
                "-O2",
                "-shared",
                "-fPIC",
                str(Path(__file__).with_name("reversals_branch.cpp")),
                str(Path(__file__).with_name("reversals_branch_verify.cpp")),
                "-o",
                str(cls.lib),
            ],
            check=True,
        )

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def compare(self, A, g, t, domain):
        expected = exhaustive(A, g, t, 4, domain)
        for width in (1, 64):
            moves, count, active = layer(
                self.lib, A, g, t, degree=4, domain=domain, budget=width
            )
            self.assertEqual(len(expected), len(moves))
            self.assertEqual(expected, set(map(tuple, moves)))
            self.assertEqual(count[0], math.comb(len(domain) + 3, 4))
            self.assertEqual(count[4], len(set(active)))
            self.assertGreaterEqual(count[3], count[4])

    def test_brute(self):
        rng = np.random.default_rng(132770)
        for _ in range(22):
            n = int(rng.integers(3, 8))
            m = int(rng.integers(1, 10))
            A = rng.integers(0, 7, (n, m), dtype=np.uint8)
            g = rng.integers(0, 15, m)
            t = rng.integers(0, 7, n)
            self.compare(A, g, t, sorted(set(rng.integers(0, n, n))))
        self.compare(
            np.array([[1], [1], [2], [3], [4]], dtype=np.uint8),
            np.array([6]),
            np.array([5] * 5),
            [0, 2, 3, 4],
        )

    def test_boundary(self):
        n = 65
        t = np.zeros(n, dtype=np.int64)
        t[0] = 5
        A = np.zeros((n, 1), np.uint8)
        A[0, 0] = 4
        A[-1, 0] = 5
        z, c, _ = layer(self.lib, A, np.array([0]), t, degree=4, domain=list(range(n)))
        self.assertEqual(z.tolist(), [[64] * 4 + [0] * 5])
        self.assertEqual(c[0], math.comb(n + 3, 4))

    def test_projection(self):
        A, b = project_exact([({0: 1, 2: -2}, 5)], sites=2)
        self.assertEqual(A.toarray().tolist(), [[1, 0]])
        self.assertEqual(b.tolist(), [5])
        for bad in ([({0: 1, 2: 2}, 5)], [({0: 1, 1: -2}, 5)], [({0: 256}, 5)]):
            with self.assertRaises((ValueError, RuntimeError, AssertionError)):
                project_exact(bad, sites=2)

    def test_incremental(self):
        from reversals_branch_verify import forest

        rng = np.random.default_rng(815)
        c = rng.integers(-2, 6, (71, 14))
        expected = rng.integers(-10, 90, 71)
        x = rng.integers(0, 7, (32, 14))
        parents = [-1, -1, 0, 1, 1] + [i // 2 for i in range(5, len(x))]
        obs, _ = forest(self.lib, sparse.csr_matrix(c), expected, x, parents)
        for i, v in enumerate(x):
            self.assertEqual(
                obs[i], min(np.flatnonzero(c @ v < expected), default=len(c))
            )
        with self.assertRaises(ValueError):
            forest(self.lib, sparse.csr_matrix(c), expected, x, [0] + parents[1:])

    def test_shared_equalities(self):
        from reversals_branch_after import partitions
        from reversals_dual_verify import equalities

        raw = [[0, 0, 1, 1, 0, 1], [0, 1, 0, 1, 0, 1], [0, 0, 0, 1, 1, 1]]
        keys = {(0, 1): 1, (1, 2): 2, (0, 1, 2): 3}
        X = [[0, 1, 2], [1, 1, 1], [1, 0, 2]]
        for x, rows in zip(X, partitions(raw, keys, X), strict=True):
            for expected, actual in zip(equalities(raw, keys, x), rows, strict=True):
                for i in range(len(expected)):
                    self.assertEqual(
                        [u == expected[i] for u in expected],
                        [v == actual[i] for v in actual],
                    )

    def test_moves(self):
        A = np.array([[0, 1, 1, 2], [1, 1, 0, 1], [2, 1, 1, 0]])
        B = np.array([2, 2, 2])
        t = np.array([1, 1, 1, 0])
        engine = Adjacent(sparse.csr_matrix(A), B)
        generated = [tuple(x) for _, x in engine.generate(t[None, :])]
        brute = set()
        for i in range(len(t)):
            for j in range(len(t)):
                x = t.copy()
                x[i] -= 1
                x[j] += 1
                if i != j and min(x) >= 0 and (A @ x >= B).all():
                    brute.add(tuple(x))
        self.assertEqual(set(generated), brute)
        self.assertEqual(len(generated), len(brute))


if __name__ == "__main__":
    unittest.main()
