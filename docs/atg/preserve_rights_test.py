"""Finite checks for the matched physical language intervention."""

import unittest
from itertools import combinations, product

import numpy as np

from foundry_policy_common import Landscape, layout, scaffold
from preserve_rights import SEED, Pair, agreements, ft, rotate, select
from preserve_rights_audit import enumerate_clades, signature
from preserve_rights_grade import intervals
from preserve_rights_nni import neighbors, rooted, scans
from preserve_rights_nni_screen import random_minimum


class TestRights(unittest.TestCase):
    def test_force(self):
        x = rotate(ft.data(f"literal-{SEED}/test-000"), 173, 1)
        s = scaffold(x, Landscape(x))
        model = Pair(x, s)
        masks = np.arange(512)
        debt, gates = agreements(model, masks)
        np.testing.assert_array_equal(debt, model.solve(masks) - model.free)
        for i in [0, 1, 7, 48, 77, 93, 386, 511]:
            amount, labels = model.solve(np.array([i]), trace=True)
            self.assertEqual(debt[i], amount - model.free)
            expected = sum(
                1 << p
                for sub, p in model.ids.items()
                if labels[0][layout(sub, model.stars[0])]
                == labels[1][layout(sub, model.stars[1])]
            )
            self.assertEqual(gates[i], expected)

    def test_selection(self):
        rng = np.random.default_rng(SEED)
        for _ in range(50):
            n = 16
            cost = rng.integers(0, 4, n)
            gates = np.arange(n)
            ok = rng.integers(0, 2, (n, n), dtype=bool)
            ok[:, 0] = True
            opt = [0, 3]
            a, b = select(cost, gates, ok, opt)

            def grade(i, j, ok=ok, opt=opt, cost=cost):
                return (
                    ok[i].sum() == ok[j].sum(),
                    ok[i, opt].sum() != 1,
                    cost[i],
                    int(ok[i].sum()) - int(ok[j].sum()),
                    ok[i].sum(),
                    i,
                    j,
                )

            pairs = (
                (i, j)
                for i, j in product(gates, repeat=2)
                if cost[i] == cost[j]
                and (ok[i] <= ok[j]).all()
                and (ok[i, opt] == ok[j, opt]).all()
            )
            self.assertEqual((a, b), min(pairs, key=lambda q: grade(*q)))

    def test_exposure_fallback(self):
        cost = np.array([0, 2])
        gates = np.arange(2)
        allowed = np.array([[True, False], [True, True]])
        self.assertEqual(select(cost, gates, allowed, [0]), (0, 0))
        cost[1] = 0
        self.assertEqual(select(cost, gates, allowed, [0]), (0, 1))
        self.assertEqual(select(cost, gates, allowed, [0, 1]), (0, 0))

    def test_named_signature(self):
        tips = {"a": 1, "b": 2, "c": 4}
        u = (b"A", (1, 2))
        v = (b"C", (2, 4))
        left = (b"A", (3, 4))
        right = (b"C", (1, 6))
        edges = {
            (None, 7, left),
            (None, 7, right),
            (left, 3, u),
            (left, 4, 4),
            (right, 1, 1),
            (right, 6, v),
            (u, 1, 1),
            (u, 2, 2),
            (v, 2, 2),
            (v, 4, 4),
        }
        forms = enumerate_clades(edges)
        self.assertEqual(
            set(forms),
            {signature(t, tips) for t in [(("a", "b"), "c"), ("a", ("b", "c"))]},
        )
        self.assertEqual(
            signature(("b", ("a", "c")), tips), signature((("c", "a"), "b"), tips)
        )

    def test_directed_exchanges(self):
        x = ft.data(f"literal-{SEED}/test-000")
        g = Landscape(x)
        s = scaffold(x, g)
        labels = []
        for code in [0, 1, 7, 213]:
            t = layout(s, ft.tree(x, 0, code))
            variants = [rooted(u) for u in neighbors(t)]
            self.assertEqual(len(set(variants)), 52)
            labels.append(g.score(t))
        result = scans(x, s, [0, 1, 7, 213], min(labels))
        self.assertEqual(len(result), 4)

    def test_random_minimum(self):
        prices = [2, 4, 4, 12, 16]
        for k in range(1, len(prices) + 1):
            values = [min(t) for t in combinations(prices, k)]
            self.assertAlmostEqual(random_minimum(prices, k), sum(values) / len(values))

    def test_intervals(self):
        z = intervals([-2, 0, 2, 0])
        self.assertEqual(
            (z["difference"], z["ties"], z["positive"], z["negative"]), (0, 2, 1, 1)
        )
        self.assertEqual(intervals([1] * 32)["low"], 32)
        self.assertIsNone(intervals([]))


if __name__ == "__main__":
    unittest.main()
