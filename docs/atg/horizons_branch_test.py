"""Small exact checks for labelled closure, masking and cap arithmetic."""

import unittest
from itertools import combinations

from horizons_branch_mask import Trace, cover, covers, masked, ownership, price, wire
from horizons_branch_price import matrix


class TestCover(unittest.TestCase):
    def test_graph(self):
        edges = tuple((1 << i) | (1 << j) for i, j in combinations(range(5), 2))
        for graph in range(1 << len(edges)):
            included = tuple(e for j, e in enumerate(edges) if graph >> j & 1)
            exact = min(
                (m for m in range(32) if all(m & e for e in included)),
                key=lambda x: (x.bit_count(), x),
            )
            self.assertEqual(cover(included), exact)

    def test_trace(self):
        g = Trace(6)
        g.connect(0, 1, 1)
        g.connect(2, 3, 2)
        g.connect(4, 5, 4)
        g.connect(0, 2, 8)
        self.assertIsNone(g.reason(0, 4))
        self.assertEqual(g.reason(1, 3), 11)
        g.connect(4, 0, 16)
        # A proof via the common root may also include redundant labels.
        self.assertEqual(g.reason(1, 5) & 21, 21)

    def test_cap(self):
        # If any set of premises fails, the resulting vertex-cover union
        # must still charge for all path claims it has disabled, up to D.
        obligations = [(0, 1, 1), (0, 2, 3), (0, 3, 1), (1, 3, 4), (1, 2, 4), (2, 3, 2)]
        masks = covers(4, obligations, 3)
        for subset in range(8):
            missing = 0
            for j, m in enumerate(masks):
                if subset >> j & 1:
                    missing |= m
            for i, j, b in obligations:
                if b & subset:
                    self.assertTrue(missing & ((1 << i) | (1 << j)))
            for debit in range(1, 5):
                paid = sum(
                    min(debit, m.bit_count())
                    for j, m in enumerate(masks)
                    if subset >> j & 1
                )
                self.assertGreaterEqual(paid, min(debit, missing.bit_count()))

    def test_tight_paths(self):
        raw = [[0, 1, 0, 1], [0, 0, 1, 1]]
        row = {
            "site": 0,
            "paths": [[0, 1], [2, 3]],
            "supports": [],
            "single": [1],
            "terms": [[0, 1], [1, 1]],
            "rhs": 1,
        }
        new, delta = masked(raw, {}, row)
        self.assertEqual(delta, 1)
        self.assertEqual(new["masks"], [1])
        self.assertEqual(wire(new), "kind=p index=1 n=0 d=1 terms=1:2,2:1,4:3,0:1")
        with self.assertRaises(ValueError):
            ownership(raw, row["paths"], [])
        with self.assertRaises(ValueError):
            price(raw, {}, dict(row, paths=[[0, 1], [1, 2]]))
        with self.assertRaises(ValueError):
            price(raw, {}, row, [4])
        with self.assertRaises(ValueError):
            masked(raw, {}, dict(row, rhs=2))
        with self.assertRaises(ValueError):
            matrix([dict(row, terms=[[0, 1], [0, 1]])])


if __name__ == "__main__":
    unittest.main()
