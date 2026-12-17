"""Small exact checks for the delayed screen."""

import unittest
from itertools import permutations

import numpy as np
from bundles_probe import choose, compressed, evaluate, marked
from bundles_probe_bridge import tag
from bundles_probe_gate import gate


def fixture():
    x = {"reference": "A", "leaves": dict(zip("abcd", "ACCA", strict=True))}
    _, tip, weights = compressed(x)
    star = {(None, 15, "root"), *(("root", j, j) for j in (1, 2, 4, 8))}
    old = {
        (None, 15, "paid"),
        ("paid", 7, "left"),
        ("paid", 8, 8),
        ("left", 3, "ab"),
        ("left", 4, 4),
        ("ab", 1, 1),
        ("ab", 2, 2),
    }
    new = {
        (None, 15, "donor"),
        ("donor", 7, "right"),
        ("donor", 8, 8),
        ("right", 1, 1),
        ("right", 6, "bc"),
        ("bc", 2, 2),
        ("bc", 4, 4),
    }
    return tip, weights, star, old, new


class ProbeTest(unittest.TestCase):
    def test_gate_requires_three_sources(self):
        # A paid prefix, one connector and one terminal substitution. Each
        # single input is a complete tree over the same five named leaves.
        root = (b"A", (15, 16))
        other = (b"B", (15, 16))
        p = (b"C", (7, 8))
        n = (b"D", (3, 4))
        fresh = (b"E", (3, 4))
        u = (b"F", (1, 2))
        changed = (b"G", (1, 2))
        h = (b"H", (1, 2, 4, 8, 16))
        tail = (b"I", (7, 8, 16))
        founder = {(None, 31, h), *((h, k, k) for k in h[1])}

        def branch(a, b):
            return {(a, 3, b), (a, 4, 4), (b, 1, 1), (b, 2, 2)}

        def first(r, a):
            return {
                (None, 31, r),
                (r, 15, p),
                (r, 16, 16),
                (p, 7, a),
                (p, 8, 8),
            } | branch(a, u)

        paid = founder | first(root, n)
        a = first(other, fresh)
        b = {(None, 31, tail), (tail, 7, fresh), (tail, 8, 8), (tail, 16, 16)} | branch(
            fresh, changed
        )
        graphs = [paid, founder | a | b, paid | a, paid | b]
        leaf = {k: np.zeros((1, 1, 2), dtype=np.int16) for k in h[1]}
        _, bits = marked(leaf, np.ones(1, dtype=np.int64), graphs)
        self.assertEqual(gate(graphs), (len(bits), int(((bits & 3) == 3).sum()), 1))
        self.assertEqual(int((bits == 15).sum()), 1)

    def test_isolated(self):
        tip, w, h, p, b = fixture()
        r = evaluate(tip, w, h, h | p, h, b)
        self.assertEqual((r["job2"], r["cached"], r["both"]), (2, 1, 1))
        self.assertEqual((r["novel"], r["mixed"], r["triple"]), (0, 0, 0))

    def test_masks(self):
        tip, w, h, p, b = fixture()
        # A further link allows the paid parent to select the alternate left child.
        a = h | {("paid", 7, "right")}
        graphs = [h | p, a | b, p | h | b]
        for gs in permutations(graphs):
            prices, bits = marked(tip, w, gs)
            self.assertEqual(sorted(prices.tolist()), [1, 1, 2, 2])
            self.assertEqual(prices[bits == 7].tolist(), [1])
            for i, g in enumerate(gs):
                self.assertEqual(
                    int(((bits & (1 << i)) == 0).sum()), 2 + int(g == graphs[2])
                )

    def test_equal_edge_cost(self):
        old = [0, 1, 3]
        rows = [[0, 1, 3], [1, 1, 3], [2, 1, 3]]
        i, a, b = tag(old, rows)
        self.assertEqual(i, 1)
        self.assertEqual(sum(v != w for v, w in zip(a, b, strict=True)), 1)
        for other in rows:
            self.assertEqual(
                np.count_nonzero(np.array(a) != other),
                np.count_nonzero(np.array(b) != other),
            )

    def test_sampling(self):
        rows = [
            {
                "case": c,
                "parent": p,
                "method": "shared",
                "cache_gain": int(c == "a"),
                "novel": 0,
                "pair_only": 0,
            }
            for c in "abcd"
            for p in ("p001", "p000")
        ]
        choices = choose(rows)
        self.assertEqual(choices, choose(list(reversed(rows))))
        self.assertEqual(len(choices), 4)
        self.assertEqual(choices[0]["parent"], "p000")


if __name__ == "__main__":
    unittest.main()
