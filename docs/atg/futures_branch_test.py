"""Small exact checks for decrement compatibility, repeated units and cuts."""

import itertools
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from futures_branch import layer


def exhaustive(matrix, slack, t, d, domain):
    result = []
    for up in itertools.combinations_with_replacement(domain, d):
        for down in itertools.combinations_with_replacement(
            [i for i in np.flatnonzero(t) if i not in up], d + 1
        ):
            if (np.bincount(down, minlength=len(t)) > t).any():
                continue
            if (
                matrix[list(up)].sum(axis=0, dtype=np.int64) + slack
                >= matrix[list(down)].sum(axis=0, dtype=np.int64)
            ).all():
                result.append((*up, *down))
    return set(result)


class TestLayer(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.lib = Path(cls.work.name) / "solver.so"
        subprocess.run(
            [
                "g++",
                "-std=c++20",
                "-fPIC",
                "-O2",
                "-shared",
                str(Path(__file__).with_name("futures_branch.cpp")),
                "-o",
                str(cls.lib),
            ],
            check=True,
        )

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def compare(self, A, g, t, d, domain):
        expected = exhaustive(A, g, t, d, domain)
        for width in (1, 256):
            moves, stats, active = layer(
                self.lib, A, g, t, budget=width, degree=d, domain=domain
            )
            self.assertEqual(len(expected), len(moves))
            self.assertEqual(expected, set(map(tuple, moves)))
            self.assertEqual(len(set(active)), stats[-1])
            self.assertEqual(stats[-2], stats[-1] + len(moves))

    def test_equal_columns_and_repeats(self):
        for d in (2, 3, 4):
            self.compare(
                np.array([[0, 1], [1, 1], [2, 1], [4, 1]], np.uint8),
                np.array([0, 2]),
                np.array([5] * 4),
                d,
                list(range(4)),
            )

    def test_random(self):
        rng = np.random.default_rng(20261)
        for d in (2, 3, 4):
            for _ in range(12):
                n, m = map(int, rng.integers(3, 7, 2))
                T = rng.integers(0, d + 2, n)
                A = rng.integers(0, 6, (n, m), dtype=np.uint8)
                g = rng.integers(0, 8, m)
                domain = list(range(n)) if d < 4 else sorted(set(rng.integers(0, n, n)))
                self.compare(A, g, T, d, domain)

    def test_native_relaxation(self):
        from futures_branch_native import project

        original = [
            ({0: 1, 2: -2}, 5),
            ({0: 1, 2: 2}, 4),
            ({1: 257}, 1),
            ({0: 3, 1: -1}, 6),
        ]
        A, b, ids = project(original, 2)
        self.assertEqual(ids.tolist(), [0, 3])
        self.assertEqual(A.toarray().tolist(), [[1, 0], [3, 0]])
        self.assertEqual(b.tolist(), [5, 6])

    def test_mask_word_edge(self):
        # Force all three increases on the last column to test the last word.
        for n in (63, 64, 65):
            t = np.zeros(n, dtype=int)
            t[0] = 4
            A = np.zeros((n, 1), dtype=np.uint8)
            A[0, 0] = 3
            A[-1, 0] = 4
            ans, stats, _ = layer(self.lib, A, np.array([0]), t, degree=3)
            self.assertEqual(ans.tolist(), [[n - 1, n - 1, n - 1, 0, 0, 0, 0]])
            self.assertEqual(stats[0], n * (n + 1) * (n + 2) // 6)


if __name__ == "__main__":
    unittest.main()
