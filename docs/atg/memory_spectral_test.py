"""Small independent checks for projection forecasting, streams and face games."""

import subprocess
import tempfile
import unittest
from itertools import product
from pathlib import Path
from types import SimpleNamespace

import numpy as np
from memory_spectral import Oracle, Solver, choose, exact, feature_table, rr
from memory_spectral_face import sample
from memory_spectral_native import extend
from scipy.sparse import csr_matrix


class AutonomousTests(unittest.TestCase):
    def test_streams(self):
        with tempfile.TemporaryDirectory() as d:
            so = Path(d) / "kernel.so"
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-O2",
                    "-fPIC",
                    "-shared",
                    Path(__file__).with_name("memory_spectral.cpp"),
                    "-o",
                    so,
                ],
                check=True,
            )
            codes = list(zip(*product(range(2), repeat=5), strict=True))
            data = Oracle(codes + [codes[1]], so)
            # Duplicate pattern must use its cheapest *named* site.
            js, cost = data.prices(np.array([0, 2, 0, 0, 0, 0], float))
            self.assertEqual(js[1], 5)
            all_paths, all_rows, _ = data.generate([0, 1, 2, 3, 4], js, cost, 0, 89, 6)
            self.assertEqual(len(all_rows), 5)
            for batch in ([3, 1], [1], [2, 4, 0, 3, 1]):
                traces, rows, bill = data.generate(batch, js, cost, 0, 89, 6)
                self.assertEqual(bill, sum(x[2] for x in traces))
                for i, j in enumerate(batch):
                    self.assertEqual(traces[i], all_paths[j])
                    self.assertEqual(rows[i], all_rows[j])
                    self.assertEqual(rows[i][0], (0, 2, 3, 4, 5))
                    self.assertEqual(rows[i][1], 26)

    def test_mask(self):
        logs = [
            (np.array([2]), np.array([[2.0]]), np.ones(1)),
            (np.array([2, 0]), np.array([[-1.0, 1.0], [0, 0]]), np.array([1.0, 0.0])),
        ]
        x = feature_table(
            np.arange(3),
            SimpleNamespace(cost=np.ones(3)),
            np.zeros(3),
            None,
            [],
            logs,
            2,
        )
        self.assertEqual(x[2, 3], 2)
        self.assertEqual(x[2, 5], 1.5)
        self.assertEqual(x[2, 6], 2)
        self.assertEqual(x[0, 6], 1)
        self.assertEqual(x[1, 6], 0)
        self.assertEqual(x[0, 9], 0)

    def test_quotas(self):
        rng = np.random.default_rng(42)
        X = rng.normal(size=(24, 16))
        logs = [(X, rng.normal(size=len(X))) for _ in range(2)]
        for m in (
            "random",
            "paid",
            "direct",
            "spectral",
            "residual",
            "history",
            "rare",
            "normalized",
            "shuffle",
        ):
            ids, forecasts = choose(X, logs, m, 8, 2, 2, 123)
            self.assertEqual(len(set(ids)), 8)
            repeat, other = choose(X, logs, m, 8, 2, 2, 123)
            np.testing.assert_array_equal(ids, repeat)
            np.testing.assert_allclose(forecasts, other)

    def test_carry(self):
        # Two cheap sites sharing a single row. Add the separate row.
        bank = rr.banks.Bank(2, 0, csr_matrix([[1, 1]]), np.array([1]), {})
        h = Solver(bank)
        _, x, y, _ = h.solve(bank)
        self.assertEqual(exact(bank, x, y), ("1", "1"))
        clone = Solver(bank, h.h.getBasis())
        expected = rr.extend(bank, {(0, 1): 2})
        clone.add(expected.rows[1:], expected.rhs[1:])
        v, w, p, _ = clone.solve(expected)
        self.assertAlmostEqual(v, 2.0)
        self.assertEqual(exact(expected, w, p), ("2", "2"))
        self.assertEqual(h.solve(bank)[0], 1.0)

    def test_convex_hull(self):
        x = np.array([[1.0, -1.0], [-1.0, 1.0]])
        self.assertEqual(sample(x)[0], 0.0)
        self.assertEqual(sample(np.maximum(x, 0))[0], 0.5)

    def test_recipe(self):
        d = "BANK1 2 2 0 1 1\nR 1 1 1 0 1\nR 1 1 1 0 1\nP 0 0 0\nK 2 1 0 1\n"
        z = extend(d, {(0, 1): 2}).splitlines()
        self.assertEqual(z[0], "BANK1 2 2 0 2 1")
        self.assertEqual(z[2], "R 2 1 2 0 1 1 1")
        self.assertEqual(z[5], "P 5 2 2 1 1 2 1")
        self.assertEqual(z[6], "K 2 1 0 1")


if __name__ == "__main__":
    unittest.main()
