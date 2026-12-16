"""Small oracle checks for temporal matching, conditional pricing and selection."""

import unittest
from itertools import combinations, product

import numpy as np
from flow_natural import Frame
from response_history import answers, menus, opportunity, project, uniform_top
from response_history_ties import boundary, discount, independent


def toy(order, active, installed=()):
    # Replacing a menu can renumber every old mark.
    def key(j):
        return [14, 0, 9 + j]

    rows = {r: [[[], price]] for r, price in [(0, 13), (1, 14)]}
    if 1 in order:
        rows[0].append([[order.index(1)], 12])
    for a, b in active:
        rows[0].append([sorted([order.index(a), order.index(b)]), 10])
    return Frame(
        {
            "name": "toy",
            "edges": [key(m) for m in order],
            "installed": [key(m) for m in installed],
            "roots": {k: {"prices": v} for k, v in rows.items()},
        }
    )


class TemporalTest(unittest.TestCase):
    def setUp(self):
        self.old = toy([1, 0, 3], [(0, 1)])
        self.now = toy([0, 1, 2, 3], [(0, 1), (0, 2), (0, 3)])

    def test_inactive_and_missing(self):
        rows = project(self.old, self.now)
        active = rows[0, 3, 1]
        unknown = rows[0, 3, 2]
        inactive = rows[0, 3, 3]
        p = len(active["partners"])
        q = len(active["available"])
        self.assertEqual(
            [
                (z["available"][p + 1], z["ids"][q + 1])
                for z in [active, unknown, inactive]
            ],
            [(1, 1), (0, 0), (1, 0)],
        )
        self.assertEqual([z["old"][-2] for z in [active, unknown, inactive]], [0, 0, 1])
        self.assertEqual(project(self.old, toy([1], [])), {})

    def test_installed_anchor_and_partner(self):
        after = toy([2, 1], [(1, 2)], [0, 3])
        self.assertEqual(opportunity(self.now, after, 0, 1), (1, 1))
        self.assertEqual(opportunity(self.now, after, 1, 0), (0, 1))
        self.assertEqual(opportunity(self.now, after, 3, 0), (0, 2))
        x = menus(self.old, self.now)
        independent(self.now, after, x, answers(x, self.now, after))

    def test_rotated(self):
        after = toy([3, 0, 1, 2], [(0, 1), (0, 3)])
        x = menus(self.old, self.now)
        independent(self.now, after, x, answers(x, self.now, after))

    def test_discount(self):
        # Directly enumerate one common price shock per scenario.
        actual = discount(self.now, 0, 1)
        for d, k in product([1, 2, 3], range(2)):
            hold = min(13 - d * (k == 0), 14 - d * (k == 1))
            submit = min(10 - d * (k == 0), 14 - d * (k == 1))
            self.assertEqual(actual[d - 1, k], hold - submit)

    def test_price_boundary(self):
        # Exhaustive maximum under lexicographic price then probability.
        for n in range(1, 5):
            for k in range(1, n + 1):
                for values in product([0, 1], repeat=n):
                    p = np.array(values)
                    for left in product([0, 0.5, 1.0], repeat=n):
                        q = np.array(left)
                        subsets = list(combinations(range(n), k))
                        scores = [(sum(p[list(t)]), sum(q[list(t)])) for t in subsets]
                        rows = [
                            t
                            for t, v in zip(subsets, scores, strict=True)
                            if v == max(scores)
                        ]
                        oracle = np.array(
                            [sum(j in t for t in rows) / len(rows) for j in range(n)]
                        )
                        np.testing.assert_allclose(boundary(p, q, k), oracle)
        np.testing.assert_allclose(uniform_top([2, 1, 1, 0], 2), [1, 0.5, 0.5, 0])


if __name__ == "__main__":
    unittest.main()
