"""Small independent checks for coupled ranking, reoptimization and replacement bounds."""

import json
import tempfile
import unittest
from pathlib import Path

import numpy as np
from alternatives_dual import modes, rank
from alternatives_dual_distance import relaxation
from alternatives_dual_follow import perturb
from alternatives_dual_grade import freeze, score
from alternatives_dual_lp import fit
from alternatives_dual_menu import gaps, menu
from construct_records_bank import Bank
from foundry_face import digest
from scipy.sparse import csr_matrix


class Pricing(unittest.TestCase):
    def test_menu(self):
        for bad in [
            [[1, 0], 4],
            [[3, 3], 2],
            [[667, 668], 1],
            [[1], 3],
            [[2, 4], 0],
            [[True, 3], 4],
        ]:
            with self.assertRaises(ValueError):
                menu([bad])
        m = menu([[[2, 3], 1], [[2, 3], 2]])
        pts = np.zeros((3, 667), np.int64)
        pts[:, 2] = [1, 2, 3]
        self.assertEqual(gaps(m, pts).tolist(), [[1, 0, -1]])
        self.assertEqual(score(m, pts, np.array([1, 3]))["live"], [0, 2])

    def test_frozen(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)
            out = path / "test"
            out.write_text("foo")
            (path / "freeze.json").write_text(
                json.dumps({"files": {"test": digest(out)}})
            )
            freeze(path)
            out.write_text("bar")
            with self.assertRaises(ValueError):
                freeze(path)

    def test_modes(self):
        rng = np.random.default_rng(42)
        now = rng.normal(size=(30, 3))
        hist = rng.normal(size=(30, 20))
        w = np.ones(20) / 20
        z = modes(hist, now, w)
        self.assertTrue(np.allclose(z.T @ np.clip(now, -2, 1), 0))
        self.assertTrue(np.allclose(z.mean(axis=0), 0))
        self.assertAlmostEqual(float(np.mean(np.sum(z * z, axis=1))), 1.0)
        flat = modes(np.ones_like(hist), now, w)
        self.assertFalse(np.any(flat))

    def test_prefix(self):
        rng = np.random.default_rng(23)
        inputs = (
            rng.normal(size=(21, 3)),
            rng.random((21, 4)),
            np.ones(4) / 4,
            rng.random(21),
        )
        full = rank(*inputs, 40)
        sub = rank(*inputs, 4)
        for k, r in full.items():
            self.assertEqual(sorted(r), list(range(21)))
            self.assertTrue(np.array_equal(r[:4], sub[k]))

    def test_box(self):
        # The first row can be relaxed by deleting a negative occurrence load.
        b = Bank(
            3,
            0,
            csr_matrix([[2, 1, 0, -1], [0, 0, 0, 1], [0, 1, 2, 0]], dtype=np.int64),
            np.array([2, 1, 1]),
            {},
        )
        p = np.array([1, 1, 0, 1], np.int64)
        out, n = relaxation(b, p)
        self.assertEqual(n, 2)
        self.assertEqual(set(map(tuple, out.tolist())), {(0, 2, 0), (1, 0, 1)})

    def test_random_relaxation(self):
        rng = np.random.default_rng(811)
        for _ in range(20):
            base = rng.integers(0, 4, (18, 6))
            coef = np.column_stack([base, rng.integers(-1, 2, (18, 2))])
            point = rng.integers(0, 4, 8)
            rhs = coef @ point - rng.integers(0, 4, 18)
            b = Bank(6, 0, csr_matrix(coef), rhs, {})
            mask = np.max(coef[:, 6:], axis=1) <= 0
            near, n = relaxation(b, point)
            self.assertEqual(n, int(mask.sum()))
            expected = []
            for i in np.flatnonzero(point[:6]):
                for j in range(6):
                    x = point[:6].copy()
                    x[i] -= 1
                    x[j] += 1
                    if i != j and np.all(base[mask] @ x >= rhs[mask]):
                        expected.append(tuple(x))
            self.assertEqual(expected, list(map(tuple, near)))

    def test_game(self):
        b = Bank(
            3,
            1,
            csr_matrix([[1, 1, 0], [0, 1, 1]], dtype=np.int64),
            np.array([1, 1]),
            {},
        )
        warm = np.array([0])
        offers = {(0, 2): 1}
        base, _ = fit(b, warm, {})
        self.assertAlmostEqual(base["LP"], 2.0)
        face, picks = fit(b, warm, offers, 2.0000001)
        self.assertEqual(picks.tolist(), [0])
        self.assertAlmostEqual(face["predicted"], 2.5)
        trial, _ = fit(b, warm, offers)
        self.assertAlmostEqual(trial["LP"], 2.5)

    def test_perturbation(self):
        row = (2, 7, 9, 10, 14, 18)
        for k in range(4):
            q = perturb([row], k, np.random.default_rng(5), {7})[0]
            self.assertTrue(7 in q and len(q) == len(row) - k)


if __name__ == "__main__":
    unittest.main()
