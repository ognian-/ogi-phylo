"""Small algebra, membership, scheduling, and v6 shift checks."""

import tempfile
import unittest
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from futures_dual_edit import completions
from futures_dual_grade import grade, prefix
from futures_dual_issue import shift
from futures_dual_prices import Bank, priority, winners
from futures_dual_squares import packed
from futures_dual_union import matrix


def cache(root):
    keys = [[1, 4], [2, 4, 5], [1, 6], [1, 5, 8], [6, 9], [7, 10]]
    m = incidence(keys, 667)
    inv = m.tocsc()
    tree = np.ones(667, np.int16)
    B = np.array([1, 1, 1, 1, 2, 2])
    np.savez(
        root / "cache.npz",
        B=B,
        tree=tree,
        base=m @ tree - B,
        root=m @ tree - B,
        offsets=m.indptr,
        sites=m.indices,
        starts=inv.indptr,
        rows=inv.indices,
        first=np.array(3),
    )
    return Bank(root / "cache.npz"), m, keys


class Checks(unittest.TestCase):
    def test_signed_repeat(self):
        with tempfile.TemporaryDirectory() as name:
            b, m, keys = cache(Path(name))
            x = b.tree.copy()
            x[1] += 2
            x[4] -= 1
            q = b.slacks(x)
            np.testing.assert_array_equal(q, m @ x - b.B)
            self.assertEqual(keys, [b.key(i) for i in range(len(keys))])
            with self.assertRaises(ValueError):
                b.slacks(-x)
            with self.assertRaises(ValueError):
                b.slacks(x[1:])

    def test_priority(self):
        with tempfile.TemporaryDirectory() as name:
            b, _m, _keys = cache(Path(name))
            x = b.tree.copy()
            x[1] = 0
            gap = b.slacks(x)
            for mode in ("uniform", "signed", "balanced"):
                ids = priority(b, gap, 0, 2, [1], np.random.default_rng(515), mode)
                self.assertEqual(len(ids), len(set(ids)))
                self.assertTrue((gap[ids] == 0).all())

    def test_mask(self):
        with tempfile.TemporaryDirectory() as name:
            b, _m, keys = cache(Path(name))
            ids = np.array([1, 5, 0, 2])
            packed_values = packed(b, ids)
            self.assertEqual(packed_values.shape, (4, 65))
            for i, z in zip(ids, packed_values, strict=True):
                self.assertEqual(keys[i], z[1 : z[0] + 1].tolist())

    def test_response(self):
        keys = [[0, 1], [1, 2], [2, 3], [3, 4]]
        edge = np.array([[0, 1, 1, 1], [2, 3, 1, 1], [1, 2, 1, 1]])
        x = np.ones((3, 667), int)
        x[0, [0, 1]] = 0
        x[1, [3, 4]] = 0
        cost = np.ones(4, int)
        rows = winners(edge, keys, cost, x, np.ones(3, bool))
        A, B = matrix(rows)
        np.testing.assert_array_equal(
            (A @ x.T < B[:, None]).any(0), [True, True, False]
        )
        self.assertEqual(len(rows), 2)
        self.assertFalse(winners(edge, keys, cost, x, np.array([False, False, True])))

    def test_multiplicity(self):
        A, B = matrix([[[1, 2], 2], [[[1, 3], [2, 3]], [1, 1], 2]])
        self.assertEqual(A[1, 3], 2)
        self.assertEqual(B.tolist(), [2, 4])

    def test_prefix(self):
        stats = [
            {"pairs": [n], "covered": k} for k, n in enumerate([20, 0, 40, 0], start=1)
        ]
        self.assertEqual(prefix(stats, 20), {"steps": 2, "pairs": 20, "hits": 2})
        self.assertEqual(prefix(stats, 19)["hits"], 0)
        self.assertEqual(prefix(stats, 60)["hits"], 4)

    def test_unpaid_operand(self):
        x = np.ones((1, 667), int)
        x[0, [0, 1]] = 0
        x[0, [2, 3]] = 3
        scores = grade([[[[0, 1], [2, 3]], [1, 1], 1]], x)
        self.assertEqual(scores["hits"], 0)
        self.assertEqual(scores["primitive"], 0)

    def test_paid_slack(self):
        x = np.ones((4, 667), int)
        x[0, [0, 1]] = 0
        x[1, [1, 3]] = 0
        x[2, 1] = 0
        scores = grade([[[[0, 1], [2, 3]], [1, 1], 2]], x)
        self.assertEqual(list(scores.values()), [4, 3, 1, 1, 1])

    def test_shift(self):
        old = "kind=leaf d=1 terms=3:2,4:7,509:802\n"
        self.assertEqual(shift(old, 4, 5), "kind=leaf d=1 terms=3:2,9:7,514:802\n")

    def test_completions(self):
        edits = set(completions([1, 2, 3], {2}, {3, 4, 5}, np.random.default_rng(13)))
        self.assertIn((1, 3, 4, 5), edits)
        self.assertIn((1, 2, 3, 4), edits)
        self.assertTrue(all(tuple(sorted(set(v))) == v for v in edits))
        self.assertTrue(
            all(
                len(v) <= 32
                for v in completions(
                    range(32), {2, 3}, {32, 33}, np.random.default_rng(13)
                )
            )
        )


if __name__ == "__main__":
    unittest.main()
