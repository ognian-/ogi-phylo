"""Small independent checks of owner, incidence and paired-label pricing."""

import unittest
from itertools import product
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

from foundry_policy import (
    SEED,
    Blocks,
    Chart,
    Landscape,
    Supports,
    assign,
    encode_source,
    ft,
    native,
    rights,
    signatures,
)
from foundry_policy_common import layout, pair_assignment, scaffold
from foundry_policy_subsets import Pair
from foundry_policy_transfer import identify


class TestLabels(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.x = ft.data(f"literal-{SEED}/test-000")
        cls.star = [ft.tree(cls.x, 0, i) for i in [0, 255]]
        cls.scheme = scaffold(cls.x, Landscape(cls.x))

    def test_scaffold_transfer(self):
        for a, k in [(0, 0), (0, 154), (1, 37), (1, 255)]:
            t = layout(self.scheme, ft.tree(self.x, a, k))
            self.assertEqual(identify(self.x, t), (self.scheme, a, k))

    def test_sankoff(self):
        from repl import assign_tree

        x = self.x
        root, sites, _ = signatures(x)
        for k in (0, 255, 318, 511):
            t = ft.tree(x, *divmod(k, 256))
            states, total, ua = assign_tree(
                t,
                {n: row.encode() for n, row in x["leaves"].items()},
                x["reference"].encode(),
            )
            self.assertEqual(assign(x, t), (states, total))
            self.assertEqual(total, int(sites[k].sum()))
            self.assertEqual(ua, sum(b.bit_count() for b in root[k][1]))

    def test_product_dp(self):
        pair = Pair(self.x, self.scheme)
        masks = np.arange(512)
        cost = pair.solve(masks)
        support = pair.support(masks)
        _, _, free, joint = pair_assignment(self.x, self.scheme, self.star, "shared")
        self.assertEqual((cost[0], cost[-1]), (sum(free), joint))
        self.assertEqual((support[0].sum(), support[-1].sum()), (2, 256))
        for bit in range(pair.n):
            forced = masks | (1 << bit)
            self.assertTrue(np.all(cost[forced] >= cost))
            self.assertTrue((support[forced] | ~support).all())
        for k in [0, 1, 7, 160, 511]:
            amount, labels = pair.solve(np.array([k]), trace=True)
            self.assertEqual(amount, cost[k])

            def tally(node, states, parent):
                row = np.array(states[node])
                return int((row != parent).sum()) + (
                    0
                    if isinstance(node, str)
                    else sum(tally(t, states, row) for t in node)
                )

            ua = np.array([b"ACGT".index(k) for k in self.x["reference"].encode()])
            self.assertEqual(
                amount,
                sum(tally(t, l, ua) for t, l in zip(pair.trees, labels, strict=True)),
            )
            for s, i in pair.ids.items():
                if k >> i & 1:
                    self.assertEqual(
                        labels[0][layout(s, self.star[0])],
                        labels[1][layout(s, self.star[1])],
                    )

    def test_tiny_pair(self):
        x = {"leaves": {"a": "C", "b": "A", "c": "C", "d": "C"}, "reference": "A"}
        scheme = ((0, 1), (2, 3))
        starts = [("a", "b", "c", "d"), ("c", "d", "a", "b")]

        def cost(order, p, i, j):
            return (
                (p != 0)
                + (i != p)
                + (j != p)
                + sum(
                    z != int(x["leaves"][o] == "C")
                    for z, o in zip([i, i, j, j], order, strict=True)
                )
            )

        states = list(product(range(4), repeat=3))
        for method in ["shared", "ties", "natural"]:
            _, _, free, target = pair_assignment(x, scheme, starts, method)
            self.assertEqual(free, [min(cost(s, *v) for v in states) for s in starts])
            self.assertEqual(
                target, min(sum(cost(s, *v) for s in starts) for v in states)
            )

    def test_conditioned_chart(self):
        x = self.x
        with TemporaryDirectory() as d:
            base = Path(d) / "base.pb"
            t = self.star[0]
            encode_source(base, x["reference"].encode(), [(t, assign(x, t)[0])])
            h = Blocks(x, base)
            chart = Chart(h, rights(native(base), h.tips))
            trees, states, _, _ = pair_assignment(x, self.scheme, self.star, "ties")
            for i, t in enumerate(trees):
                path = Path(d) / f"{i}.pb"
                encode_source(path, x["reference"].encode(), [(t, states[i])])
                chart = Chart(h, rights(native(path), h.tips), chart)
            scorer = Supports(x, h)
            expected, bounds = scorer.priced(chart)
            names = {v: k for k, v in h.tips.items()}

            def enumerate_trees(node):
                if isinstance(node, int):
                    yield names[node], frozenset()
                    return
                tag = {node} if node and sum(node[1]) in scorer.groups else set()
                groups = [
                    [item for child in options for item in enumerate_trees(child)]
                    for options in chart.slots[node].values()
                ]
                for chosen in product(*groups):
                    parts = tuple(tree for tree, _ in chosen)
                    yield (
                        parts[0] if node is None else parts,
                        tag.union(*(keys for _, keys in chosen)),
                    )

            truth = {}
            prices = []
            for tree, keys in enumerate_trees(None):
                cost = assign(x, tree)[1]
                prices.append(cost)
                for k in keys:
                    truth[k] = min(cost, truth.get(k, cost))
            self.assertGreater(len(prices), 3)
            self.assertEqual(
                (len(prices), min(prices)), (chart.derivations, expected["best"])
            )
            self.assertEqual(bounds, truth)


if __name__ == "__main__":
    unittest.main()
