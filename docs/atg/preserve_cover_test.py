"""Cross-check the packed row search against unordered transfers by enumeration."""

import itertools
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from preserve_cover import Engine
from scipy.sparse import csr_matrix


def reference(A, B, p, n, k):
    result = []
    for removed in itertools.combinations_with_replacement(range(n), k):
        for added in itertools.combinations_with_replacement(range(n), k + 1):
            if set(removed).intersection(added):
                continue
            q = p.copy()
            for i in removed:
                q[i] -= 1
            for i in added:
                q[i] += 1
            if (q >= 0).all() and (A @ q >= B).all():
                result.append(q.tobytes())
    return result


class Cover(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.lib = Path(cls.work.name) / "transfers.so"
        src = Path(__file__).with_name("preserve_cover.cpp")
        subprocess.run(
            [
                "g++",
                "-std=c++20",
                "-O2",
                "-Wall",
                "-Wextra",
                "-shared",
                "-fPIC",
                src,
                "-o",
                cls.lib,
            ],
            check=True,
        )

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def test_complete(self):
        rng = np.random.default_rng(5912)
        for n in (4, 5, 7):
            p = np.zeros(1441, dtype=np.int64)
            p[:n] = np.arange(n) % 3
            p[667] = 1
            target = int(p[:667].sum() + 1)
            for _ in range(6):
                a = np.zeros((10, 1441), dtype=np.int64)
                a[:, :n] = rng.integers(0, 4, (10, n))
                a[:, 667] = rng.integers(-2, 3, 10)
                a[0, :n] = 1
                a[0, 667] = 0
                A = csr_matrix(a)
                B = A @ p + rng.integers(-3, 2, 10)
                B[0] = target
                search = Engine(self.lib, A, B)
                for k in range(3):
                    expected = reference(A, B, p, n, k)
                    actual, _ = search.search(p, k, 375 + target, 5000)
                    self.assertCountEqual([v.tobytes() for v in actual], expected)

    def test_limit_and_signed(self):
        p = np.zeros(1441, dtype=np.int64)
        A = csr_matrix((1, len(p)), dtype=np.int64)
        B = np.zeros(1, dtype=np.int64)
        actual, _ = Engine(self.lib, A, B).search(p, 0, 376, 7)
        self.assertEqual(len(actual), 7)
        self.assertEqual(len({v.tobytes() for v in actual}), 7)
        A = csr_matrix(([-1], ([0], [11])), shape=A.shape, dtype=np.int64)
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            Engine(self.lib, A, B)


if __name__ == "__main__":
    unittest.main()
