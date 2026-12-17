"""Small exhaustive and mutation checks for the d10 replacement diagnostics."""

import subprocess
import tempfile
import unittest
from itertools import product
from pathlib import Path

import numpy as np
from scipy import sparse
from stitches_branch_box import enumerate_box
from stitches_branch_neighborhood import enumerate_once
from stitches_branch_price import claim
from stitches_branch_search import impossible
from stitches_branch_summary import greedy


class Tests(unittest.TestCase):
    def test_domain(self):
        with tempfile.TemporaryDirectory() as tmp:
            lib = Path(tmp) / "box.so"
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-O2",
                    "-fPIC",
                    "-shared",
                    str(Path(__file__).with_name("stitches_branch_box.cpp")),
                    str(Path(__file__).with_name("repairs_branch_moves.cpp")),
                    "-o",
                    str(lib),
                ],
                check=True,
            )
            rng = np.random.default_rng(23)
            for _ in range(90):
                n, m = map(int, rng.integers(1, 7, 2))
                w = rng.integers(1, 4, n)
                goal = int(rng.integers(w.sum() + 1))
                A = rng.integers(0, 5, (m, n + 1))
                A[:, -1] = rng.integers(0, goal * 4 + 1, m)
                got, data = enumerate_box(lib, A, w, goal, 5000)
                brute = {
                    z
                    for z in product(*(range(v + 1) for v in w))
                    if sum(z) == goal and (A[:, :n] @ z >= A[:, n]).all()
                }
                self.assertEqual(set(map(tuple, got)), brute)
                self.assertTrue(data["complete"])
            # One decrement followed by a transfer includes cancellations.
            t = np.zeros(667, dtype=np.int64)
            t[:5] = [3, 1, 1, 2, 2]
            A = np.zeros((4, 667), dtype=np.int64)
            A[0, :5] = [1, 1, 1, 1, 1]
            A[1, :5] = [1, 1, 2, 0, 0]
            A[2, :5] = [1, 0, 1, 2, 1]
            A[3, :5] = [0, 1, 2, 1, 1]
            rhs = np.array([8, 5, 9, 6])
            got = enumerate_once(lib, sparse.csr_matrix(A), rhs, t)
            expected = {
                z
                for z in product(range(6), repeat=5)
                if sum(z) == 8
                and np.maximum(z - t[:5], 0).sum() <= 1
                and (A[:, :5] @ z >= rhs).all()
            }
            self.assertEqual(set(map(tuple, got[:, :5])), expected)
            self.assertEqual(int(got[:, 5:].sum()), 0)

    def test_charge(self):
        supports = [[1, 4], [1, 2], [2, 4]]
        self.assertEqual(claim([supports, [2, 3, 4], 2, "f"]), ([1, 1, 2, 2, 4, 4], 11))
        self.assertEqual(
            claim([supports, [2, 3, 4], 3, "f"]), ([1] * 5 + [2] * 4 + [4] * 5, 26)
        )
        self.assertEqual(claim([[0, 1], 2, [0, 0], 3, "h"]), ([0] * 5 + [1] * 3, 9))
        self.assertEqual(claim([[[0, 1]], [3], 0]), ([0, 1], 3))
        for bad in ([2], [0, 0, 0], [1, 0], []):
            with self.assertRaises((ValueError, RuntimeError, AssertionError)):
                claim([[0, 1], 2, bad, 3, "h"])

    def test_corner(self):
        A = sparse.csr_matrix([[2, 1], [1, 1]])
        b = np.array([5, 4])
        self.assertIsNone(impossible(A, b, np.array([1, np.inf]), 3))
        self.assertEqual(impossible(A, b, np.array([1, 2]), 3), 0)
        self.assertEqual(
            greedy(np.array([[True, True, False], [True, False, True]])), [0, 1]
        )


if __name__ == "__main__":
    unittest.main()
