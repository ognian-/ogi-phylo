"""Exact path checks and differential tests of the advisory dynamic transfer kernel."""

import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from reversals_dual_transfer import run_cpp
from reversals_dual_verify import HERE, avoiding, equalities, reject


class Paths(unittest.TestCase):
    def test_quartet(self):
        raw = [[0, 0, 1, 1], [0, 1, 0, 1]]
        p = equalities(raw, {}, [0, 0])
        self.assertEqual(reject(raw, [0, 0], p, [[0, 1], [2, 3]], 1), 1)
        with self.assertRaises(ValueError):
            reject(raw, [0, 0], p, [[0, 1], [0, 3]], 1)
        with self.assertRaises(ValueError):
            reject(raw, [0, 1], p, [[0, 1], [2, 3]], 1)
        with self.assertRaises(ValueError):
            reject(raw, [0, 0], p, [[0, 2], [1, 3]], 1)
        with self.assertRaises(ValueError):
            reject(raw, [1, 0], equalities(raw, {}, [1, 0]), [[0, 1], [2, 3]], 1)

    def test_chain(self):
        raw = [[0, 0, 1, 1, 0], [0, 0, 0, 1, 1], [0, 1, 0, 0, 1]]
        p = equalities(raw, {}, [0] * 3)
        self.assertEqual(reject(raw, [0] * 3, p, [[0, 1], [2, 4]], 2), 1)
        for mask in [[1, 0, 0], [0, 1, 0]]:
            with self.assertRaises(ValueError):
                reject(raw, mask, equalities(raw, {}, mask), [[0, 1], [2, 4]], 2)

    def test_tight_supports(self):
        raw = [[0, 0, 0, 1], [1, 1, 0, 1], [0, 1, 1, 0]]
        keys = {(0, 1): 2, (0, 2): 2}
        p = equalities(raw, keys, [1, 1, 1])
        self.assertEqual(p[0][0], p[0][2])
        self.assertNotEqual(p[0][0], p[0][3])
        self.assertNotEqual(p[0][2], p[0][3])
        loose = equalities(raw, keys, [1, 1, 2])
        self.assertNotEqual(loose[0][0], loose[0][2])
        with self.assertRaises(ValueError):
            equalities(raw, keys, [1, 0, 1])

    def test_transfer(self):
        with tempfile.TemporaryDirectory() as folder:
            so = Path(folder) / "transfer.so"
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-O2",
                    "-fPIC",
                    "-shared",
                    HERE / "reversals_dual_transfer.cpp",
                    "-o",
                    so,
                ],
                check=True,
            )
            rng = np.random.default_rng(1284)
            raw = np.zeros((667, 298), np.uint8)
            raw[:6] = rng.integers(0, 3, (6, 298))
            raw[542, 1::2] = 1
            X = np.zeros((15, 667), np.int32)
            X[:, :6] = rng.integers(0, 3, (len(X), 6))
            X[:, 542] = rng.integers(0, 3, len(X))
            keys = {(0, 1): 0, (2, 4): 0, (3, 5): 0}
            keys.update({(i,): 0 for i in [*range(6), 542]})
            pairs = [[2 * i, 2 * i + 1] for i in range(10)]
            graph, hits, answer = run_cpp(raw, keys, X, pairs, so)
            for x, g, n, idx in zip(X, graph, hits, answer, strict=True):
                p = equalities(raw, keys, x)
                ex = [avoiding(raw, p, a, b) for a, b in pairs]
                for i, (a, b) in enumerate(pairs):
                    for j, (c, d) in enumerate(pairs[:i]):
                        expected = ex[i][c] == ex[i][d] or ex[j][a] == ex[j][b]
                        self.assertEqual(bool(int(g[i]) >> j & 1), expected)
                if n:
                    reject(raw, x, p, [pairs[k] for k in idx[:n]], 542)


if __name__ == "__main__":
    unittest.main()
