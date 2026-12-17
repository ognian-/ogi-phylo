"""Small independent checks for disjoint panels, displacement geometry, and parity."""

import itertools
import unittest

import numpy as np
from active_parity import add, model
from construct_records_bank import Bank
from scipy import sparse
from turns_dual_ablate import precision_models
from turns_dual_data import assign, group
from turns_dual_grade import restore
from turns_dual_rank import metric, nominate, pressure, select, transform
from turns_dual_round import candidates, dependencies, rounded


class DualTests(unittest.TestCase):
    def test_group_disjoint(self):
        sets = [[i, i + 40] for i in range(32)]
        tags = assign([[s, s[::-1]] for s in sets], 3)
        self.assertEqual(len(set(tags)), 3)
        for i, j in itertools.combinations(range(len(sets)), 2):
            bucket = assign([[sets[i], sets[j]]], 3)[0]
            self.assertEqual(bucket, tags[i] if tags[i] == tags[j] else -1)
        self.assertEqual(group([9, 8, 8], 3), group([8, 9], 3))

    def test_metric_and_low_rank(self):
        rng = np.random.default_rng(42)
        x = rng.random(8)
        A = rng.normal(size=(5, 8))
        y = rng.uniform(0.1, 0.8, 5)
        H = metric(x, A, y)
        d = rng.normal(size=8)
        energy = (
            np.sum(d * d / (x + 0.001)) + 10 * d.sum() ** 2 + 25 * y @ ((A @ d) ** 2)
        )
        self.assertAlmostEqual(d @ np.linalg.solve(H, d), energy, places=7)
        self.assertTrue(np.all(np.linalg.eigvalsh(H) > 0))
        v = precision_models(x, A, y)
        np.testing.assert_allclose(v["modes32"], H, rtol=1e-8, atol=1e-9)
        self.assertFalse(np.allclose(H, v["no_global"]))

    def test_signed_chase(self):
        rng = np.random.default_rng(66)
        M = rng.uniform(0, 1, (25, 9))
        x = rng.random(9)
        H = metric(x, M[:8], rng.uniform(0.1, 0.8, 8))
        d = rng.uniform(0.01, 2, len(M))
        # Compare implicit incomplete-column updates against a separately materialized quadratic.
        for h in (H, np.eye(9)):
            result = pressure(M, d, h, 12)
            kernel = M @ h @ M.T
            kernel += np.eye(len(d)) * (0.01 * np.median(kernel.diagonal()))
            u = np.zeros(len(d))
            seen = []
            for z in result:
                improvement = np.maximum(0, d - kernel @ u) ** 2 / kernel.diagonal()
                improvement[seen] = -1
                self.assertEqual(z, int(np.argmax(improvement)))
                seen.append(int(z))
                for _ in range(3):
                    for j in seen:
                        u[j] = max(0, u[j] + (d[j] - kernel[j] @ u) / kernel[j, j])
        np.testing.assert_array_equal(
            pressure(M, d, np.eye(9), 10), pressure(M, d, None, 10)
        )

    def test_transform_bridge(self):
        rng = np.random.default_rng(17)
        A = rng.normal(size=(40, 9))
        d = rng.uniform(0.1, 2, len(A))
        W = transform(A, A, d, d)
        np.testing.assert_allclose(
            np.column_stack([np.ones(len(A)), d]).T @ W, 0, atol=1e-9
        )
        B = np.abs(A)
        Z = sparse.csr_matrix(B)
        answer = nominate(Z, d, np.arange(20), np.arange(20, 40), np.eye(9), 10, 1)
        for rows in answer.values():
            self.assertTrue(all(i >= 20 for i in rows))
        with self.assertRaises(ValueError):
            nominate(Z, d, np.arange(21), np.arange(20, 40), np.eye(9), 10, 1)
        self.assertEqual(len(set(select(B, d, W, 15, "joint"))), 15)

    def test_odd_triangle(self):
        A = sparse.csr_matrix([[1, 1, 0], [1, 0, 1], [0, 1, 1]], dtype=np.int64)
        B = np.ones(3, dtype=np.int64)
        x = np.ones(3) * 0.5
        bits = candidates(A, B, x, np.arange(3))
        self.assertEqual(
            dependencies(bits, np.arange(3), np.zeros(3), 5), [(1, (0, 1, 2))]
        )
        M, b = rounded(A, B, [[0, 1, 2]])
        self.assertEqual(b.tolist(), [2])
        self.assertEqual(M.toarray().tolist(), [[1, 1, 1]])
        for values in itertools.product(range(3), repeat=3):
            y = np.array(values)
            if np.all(A @ y >= B):
                self.assertTrue(np.all(M @ y >= b))

    def test_signed_rounding(self):
        A = sparse.csr_matrix([[-1, 3], [2, -4]], dtype=np.int64)
        M, b = rounded(A, np.array([1, -3]), [[0], [0, 1]])
        self.assertEqual(M.toarray().tolist(), [[0, 2], [1, 0]])
        self.assertEqual(b.tolist(), [1, -1])
        with self.assertRaises(ValueError):
            rounded(A, np.array([1, -3]), [[1, 1]])

    def test_restricted_fit(self):
        # A later unused offer is intentionally far stronger than either admitted row.
        A = sparse.csr_matrix([[1, 0], [0, 1], [1, 1], [1, 1]], dtype=np.int64)
        b = Bank(2, 0, A, np.array([1, 1, 3, 200]), {})
        h = model(b)
        ids = np.array([0, 2])
        add(h, A[ids], b.rhs[ids])
        kept, detail, paid = restore(b, h, A[:2].astype(float), 2, ids, np.array([2]))
        self.assertAlmostEqual(detail["v"], 3)
        self.assertFalse(any(i == 3 for i, m in paid))
        self.assertNotIn(3, kept)
        with self.assertRaises(ValueError):
            restore(b, h, A[:2].astype(float), 2, ids, np.array([3]))


if __name__ == "__main__":
    unittest.main()
