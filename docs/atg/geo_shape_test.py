"""Exact checks for the finite signed messages, ownership, and literal cost oracle."""

import copy
import csv
import itertools
import unittest

import geo_shape as g
import numpy as np

Q = (0, 1, 2, 3)
FOUR = g.Factor(Q, (0,) * 15)
PREFER = [
    g.Factor((0, 1, 2), (1, 0, 1)),
    g.Factor((0, 2, 3), (1, 0, 1)),
    g.Factor((0, 1, 3), (1, 1, 0)),
]


def cost(name, t, prices):
    child = g.restrict(t, name)
    return prices[g.trees(name).index(child)]


def optimum(factors, names):
    return min(sum(cost(f.names, t, f.values) for f in factors) for t in g.trees(names))


class Shapes(unittest.TestCase):
    def test_connector(self):
        for pair in itertools.combinations(PREFER, 2):
            self.assertEqual(optimum(pair, Q), 0)
        self.assertEqual(optimum(PREFER, Q), 1)
        for copies in (1, 2):
            factors = PREFER + [FOUR] * copies
            edges = [(i, j) for i in range(3) for j in range(3, len(factors))]
            for edge in edges:
                self.assertEqual(g.balance(factors, [edge], 1)["bound"], 0)
            cert = g.balance(factors, edges, 1)
            self.assertEqual(g.replay(factors, edges, cert), 1)
            self.assertEqual(
                (cert["numerator"], cert["D"]), (4, 8) if copies == 1 else (48, 64)
            )
            for t in g.trees(Q):
                for (i, j), m in zip(edges, cert["messages"], strict=True):
                    names = factors[i].names
                    self.assertEqual(
                        cost(names, g.restrict(t, factors[j].names), m),
                        cost(names, t, m),
                    )
        self.assertEqual(g.balance(PREFER, [], 1)["bound"], 0)

    def test_all_one_edge_prices(self):
        # A brute-force primal on all 105 trees for two overlapping quartets.
        names = tuple(range(5))
        rng = np.random.default_rng(1162)
        for _ in range(40):
            factors = [
                g.Factor(q, tuple(map(int, rng.integers(0, 7, size=15))))
                for q in (Q, (1, 2, 3, 4))
            ]
            exact = optimum(factors, names)
            proof = g.balance(factors, [(0, 1)], 1)
            self.assertEqual(proof["numerator"], proof["D"] * exact)

    def test_rounding(self):
        zero = g.Factor(Q[:3], (0, 0, 0))
        c = {"D": 2, "numerator": 0, "bound": 0, "messages": [[1, 1, 1]]}
        # Separate ceilings of +1/2 and -1/2 would give the false bound one.
        self.assertEqual(g.replay([zero, FOUR], [(0, 1)], c), 0)
        for patch in (
            {"D": 0},
            {"D": True},
            {"D": -1},
            {"messages": [[2, 1.0, 1]]},
            {"messages": [[1, 1]]},
            {"bound": 1},
            {"numerator": 3},
        ):
            with self.assertRaises(ValueError):
                g.replay([zero, FOUR], [(0, 1)], {**c, **patch})

    def test_cost(self):
        # Independent Sankoff check with a non-A fixed reference.
        x = np.array([[1, 2], [4, 2], [8, 4], [1, 8]], dtype=np.uint8)
        ref = np.array([8, 2], dtype=np.uint8)

        def inside(t, s, k):
            if type(t) is int:
                return int(x[t, k] != s)
            return min(
                (s != a) + sum(inside(child, a, k) for child in t) for a in (1, 2, 4, 8)
            )

        expected = [[inside(t, int(ref[k]), k) for k in range(2)] for t in g.trees(Q)]
        self.assertEqual(g.fitch(x, ref).tolist(), expected)

    def test_assignment(self):
        x = np.random.default_rng(739).integers(0, 5, size=(6, 4, 15))
        brute = max(
            sum(x[i, v] for i, v in enumerate(choice)).min()
            for choice in itertools.product(range(4), repeat=len(x))
        )
        self.assertEqual(g.assignment(x)[0], brute)

    def test_malformed(self):
        with (g.DATA / "synthetic.tsv").open() as stream:
            row = list(csv.DictReader(stream, delimiter="\t"))[10]
        result, cert = g.experiment(g.DATA, row)
        self.assertEqual(g.experiment(g.DATA, row, cert), (46, 47))
        self.assertEqual(result["optimum"], 48)
        for key in ("input", "pair", "owners", "dual", "pair_dual"):
            c = copy.deepcopy(cert)
            if key == "input":
                c[key]["source"] = "tampered"
            elif key == "pair":
                c[key] = (*c[key][:2], 1 << result["blocks"])
            elif key == "owners":
                c[key].pop()
            elif key == "dual":
                c[key]["bound"] += 1
            else:
                c[key]["messages"][0][0] += 1
                c[key]["numerator"] += 2
            with self.assertRaises(ValueError):
                g.experiment(g.DATA, row, c)


if __name__ == "__main__":
    unittest.main()
