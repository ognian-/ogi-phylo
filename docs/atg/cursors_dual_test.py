"""Small regressions for projection joins, response signatures, and support pricing."""

import json
import tempfile
import unittest
from pathlib import Path

import numpy as np
from construct_records_bank import Bank
from cursors_dual_audit import cycle_rank, verify_row
from cursors_dual_rank import minimax, pivot, quotient, select, spectral, variants
from cursors_dual_reprice import clean_rows, pack
from cursors_dual_search import expand, offers
from scipy import sparse


class TestPairPricing(unittest.TestCase):
    def test_exact_overlap(self):
        raw = np.array([[0, 0, 1, 1, 1], [0, 1, 0, 1, 1], [0, 0, 0, 0, 0]])
        self.assertEqual(cycle_rank(raw, [0, 2], [1, 2]), 1)
        self.assertEqual(cycle_rank(raw, [0, 2], [0]), 0)
        b = Bank(
            667,
            375,
            sparse.csr_matrix((0, 1441), dtype=np.int64),
            np.array([], dtype=np.int64),
            {},
        )
        b = expand(b, [((0, 2), 1), ((1, 2), 3), ((0, 1, 2, 2), 5)])
        self.assertEqual(int(b.rows[2, 2]), 2)
        rec = [0, 1, 1, 1, 3, [0, 2], [1, 2]]
        self.assertTrue(verify_row(b, 2, rec, raw, 2))
        np.testing.assert_array_equal(clean_rows(b, 3), [0, 1])
        np.testing.assert_array_equal(
            pack(b.rows, np.array([1, 0]))[:, :3], [[2, 1, 2], [2, 0, 2]]
        )
        with self.assertRaises(ValueError):
            verify_row(b, 2, [0, 1, 2, *rec[3:]], raw, 2)
        with self.assertRaises(ValueError):
            verify_row(b, 2, rec, np.zeros_like(raw), 2)

    def test_maximum_only(self):
        with tempfile.TemporaryDirectory() as root:
            p = Path(root) / "rows.json"
            p.write_text(json.dumps([[[1, 1, 0], 4], [[0, 1, 1], 3], [[0, 1], 2]]))
            self.assertEqual(offers([p]), [((0, 1, 1), 4), ((0, 1), 2)])
            p.write_text("[[[667],1]]")
            with self.assertRaises(ValueError):
                offers([p])

    def test_response_and_margin(self):
        gaps = np.array([[1, -3], [1, -1], [0, 1], [2, 0]])
        first, counts = quotient(gaps, np.array([1, 2, 0, 3]))
        np.testing.assert_array_equal(first, [1, 2, 3])
        self.assertEqual(max(counts), 2)
        mix, value = minimax(np.maximum(0, gaps[first]))
        self.assertAlmostEqual(value, 2 / 3)
        np.testing.assert_allclose(mix, [0, 2 / 3, 1 / 3], atol=1e-8)
        self.assertEqual(minimax(np.zeros((2, 2)))[1], 0)

    def test_sherman_morrison(self):
        Z = np.random.default_rng(44).normal(size=(36, 8))
        lp = np.linspace(0.7, 1, len(Z))
        ids = np.arange(len(Z))
        selected = pivot(Z, lp, ids, 20)
        for k, j in enumerate(selected):
            early = Z[selected[:k]]
            gram = np.eye(8) / 500 + early.T @ early
            gain = np.log1p(np.sum(Z * np.linalg.solve(gram, Z.T).T, axis=1)) * lp
            gain[selected[:k]] = -np.inf
            self.assertEqual(j, np.argmax(gain))

    def test_no_repeats(self):
        A = sparse.csr_matrix(np.eye(6))
        g = np.array([[1, 1], [1, 0], [1, 0], [0, 0], [0, 0], [0, 1]])
        m = np.arange(6) / 10
        self.assertTrue(np.all(np.isfinite(spectral(A, m))))
        for method in (select(A, g, m, 5), variants(A, m, 5)):
            for idx in method[0].values():
                self.assertEqual(set(idx), set(range(1, 6)))


if __name__ == "__main__":
    unittest.main()
