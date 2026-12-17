"""Small controls for the d10 projection, lifting, and elimination replay."""

import unittest
from itertools import product

import alternatives_branch_chordal as ch
import numpy as np
from alternatives_branch import Projection, banks
from alternatives_branch_panel import diverse
from scipy import sparse


def model():
    """The first three bridges have unit variables and the two rectangles."""
    m = sparse.lil_matrix((676, 1441), dtype=np.int64)
    rhs = np.zeros(676, dtype=np.int64)
    for j in range(189):
        m[485 + j, j] = 1
    m[485, 667:806] = -1
    m[486, 806:899] = -1
    m[487, 899:1255] = -1
    for j in range(186):
        m[488 + j, 1255 + j] = -1
    for j, arm in enumerate(ch.ARMS):
        m[674 + j, [*arm, *ch.CENTER]] = 1
        rhs[674 + j] = 1
    return banks.Bank(667, 375, m.tocsr(), rhs, {})


class Tests(unittest.TestCase):
    def test_orders(self):
        owner = {1: 0, 2: 0, 3: 1, 4: 1}
        obs = list(product((1, 2), (3, 4)))
        seq = ch.order(owner, obs, [1])
        self.assertEqual(ch.verify_order(owner, obs, [1], seq), 0)
        for omit, bad in [([], [1, 2, 3, 4]), ([1], seq[:-1]), ([1], [*seq, seq[-1]])]:
            with self.assertRaises((ValueError, RuntimeError, AssertionError)):
                ch.verify_order(owner, obs, omit, bad)

    def test_occurrence_projection(self):
        pr = Projection(model())
        for a, b, c in product(range(3), repeat=3):
            x = np.zeros((1, 667), dtype=np.int64)
            x[0, :3] = [a, b, c]
            ok = (pr.bank.evaluate(x) >= 0).all()
            self.assertEqual(
                ok,
                any(
                    i + k >= 1 and j + k >= 1
                    for i, j, k in product(range(a + 1), range(b + 1), range(c + 1))
                ),
            )
            if ok:
                full = pr.lift(x)
                self.assertEqual(int(full[0, 667:].sum()), 1 if c else 2)
                self.assertEqual(int(pr.full.verify(full)[0]), 375 + a + b + c)

    def test_split_expansion(self):
        p = Projection(model())
        t = [0, 0, [[676, 2], [677, 5]], [[487, 3], [676, 1]]]
        old = p.expand(t)
        self.assertEqual(old[:2], [0, 0])
        for before, after in zip(t[2:], old[2:], strict=True):

            def charges(b, masses):
                rows = np.array([i for i, _ in masses])
                values = np.array([m for _, m in masses])
                return values @ b.rows[rows], values @ b.rhs[rows]

            c, rhs = charges(p.bank, before)
            d, right = charges(p.full, after)
            self.assertEqual(rhs, right)
            self.assertTrue(np.array_equal(c, d[:667]) and np.all(d[667:] <= 0))

    def test_farthest(self):
        pick, left = diverse(np.array([[0, 1], [1, 1], [4, 2], [1, 1]]), 3)
        self.assertEqual(pick, [0, 2, 1])
        self.assertEqual(int(left.max()), 0)


if __name__ == "__main__":
    unittest.main()
