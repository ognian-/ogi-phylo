"""Small independent checks for exact compensation and producer accounting."""

import random
import unittest
from functools import reduce
from itertools import product
from types import SimpleNamespace

import numpy as np
from active_temporal import CLOCKS, pool, response
from active_temporal_compact import (
    Value,
    alternative,
    combine,
    constant,
    encode,
    minimize,
    stress,
    thresholds,
)
from active_temporal_grade import calibration, schedule_opportunity
from active_temporal_profiles import summary


def exact(rows):
    f = min(c for c, _ in rows)
    b = tuple(min(x) for x in zip(*(v for _, v in rows), strict=True))
    q = tuple(min(c for c, t in rows if t[i] == v) for i, v in enumerate(b))

    def fixed(slack):
        return tuple(
            min(t[i] for c, t in rows if c <= f + slack) for i in range(len(b))
        )

    return Value(len(rows), f, sum(c == f for c, _ in rows), b, q, fixed(0), fixed(1))


class Channels(unittest.TestCase):
    def test_requires_biallelic_columns(self):
        for bad in ["G", "N"]:
            with self.assertRaisesRegex(ValueError, "biallelic"):
                encode({"reference": "A", "leaves": {"a": "C", "b": bad}})

    def test_mixed_boundaries(self):
        # Two independent choices of rooted triplet, hence four derivations.
        names = {i: str(i).encode() if i >= 10 else b"" for i in range(16)}
        edges = [(0, 0, 1, [])]
        for slot in range(2):
            for choice in range(2):
                u = 2 + 4 * slot + 2 * choice
                a = 10 + 3 * slot
                edges.extend(
                    [
                        (1, slot, u, []),
                        (u, 0, u + 1, []),
                        (u, 1, a + 2 - choice, []),
                        (u + 1, 0, a, []),
                        (u + 1, 1, a + 1 + choice, []),
                    ]
                )
        graph = SimpleNamespace(names=names, edges=edges)
        rng = random.Random(44)
        for _ in range(40):
            tips = {
                str(i): tuple(rng.randrange(2) for _ in range(4)) for i in range(10, 16)
            }
            rows = []
            for i, j in product(range(2), repeat=2):
                selected = {2 + 2 * i, 6 + 2 * j}
                arcs = [
                    (u, v)
                    for u, _, v, _ in edges
                    if u == 0
                    or (u == 1 and v in selected)
                    or u in selected
                    or (u >= 3 and u - 1 in selected)
                ]
                internal = sorted({u for u, _ in arcs} - {0})
                costs = [100] * 4
                for states in product(range(2), repeat=len(internal)):
                    label = {0: 0, **dict(zip(internal, states, strict=True))}
                    for site in range(4):
                        cost = sum(
                            label[u] != (label[v] if v < 10 else tips[str(v)][site])
                            for u, v in arcs
                        )
                        costs[site] = min(costs[site], cost)
                rows.append((sum(costs), (costs[0], sum(costs[1:]), sum(costs[:2]))))
            self.assertEqual(minimize(graph, tips, (1, 14, 3))[0], exact(rows))

    def test_integer_frontier(self):
        rng = random.Random(938)

        def rows():
            return [
                (rng.randrange(10), tuple(rng.randrange(5) for _ in range(4)))
                for _ in range(rng.randrange(1, 10))
            ]

        def fold(a):
            return reduce(alternative, (constant(c, x) for c, x in a))

        for _ in range(200):
            a, b = rows(), rows()
            joined = [
                (c + d, tuple(map(int.__add__, x, y)))
                for (c, x), (d, y) in product(a, b)
            ]
            self.assertEqual(exact(a + b), alternative(fold(a), fold(b)))
            self.assertEqual(exact(joined), combine(fold(a), fold(b)))

    def test_ties(self):
        s = summary(
            np.array([12, 10, 11, 10]),
            np.array([[2, 2, 0], [3, 4, 4], [2, 4, 2], [4, 2, 3]]),
        )
        self.assertEqual(s["whole_ties"], 2)
        np.testing.assert_array_equal(s["penalty"], [1, 0, 2])
        np.testing.assert_array_equal(s["deficit"], [1, 0, 3])
        np.testing.assert_array_equal(s["near"], [0, 0, 2])

    def test_polytomy_with_ambiguity(self):
        # The first child sends an ambiguous state for the single site.
        # Both other children force ALT. The root must pay the UA edge.
        graph = SimpleNamespace(
            names={0: b"", 1: b"", 2: b"", 3: b"a", 4: b"b", 5: b"c", 6: b"d"},
            edges=[
                (u, k, v, [])
                for u, k, v in [
                    (0, 0, 1),
                    (1, 0, 2),
                    (1, 1, 3),
                    (1, 2, 4),
                    (2, 0, 5),
                    (2, 1, 6),
                ]
            ],
        )
        value, _ = minimize(graph, {"a": (1,), "b": (1,), "c": (0,), "d": (1,)}, (1,))
        self.assertEqual(value, constant(2, (2,)))
        self.assertEqual(reduce(thresholds, (5, 6, 7), ()), (7, 7, 4))

    def test_repeated_boundaries(self):
        v, work = stress(40)
        self.assertEqual(
            v,
            Value(
                2**40,
                160,
                1,
                (40, 40, 40, 160),
                (160, 200, 160, 160),
                (40, 80, 40, 160),
                (40, 79, 40, 160),
            ),
        )
        self.assertEqual(work, {"nodes": 402, "products": 521, "peak": 1})


class Forecast(unittest.TestCase):
    def test_response(self):
        kinds = ["paths", "paths", "paid", "direct", "direct", "paid", "paid", "paid"]
        jobs = [
            {"job": i + 1, "pair": i // 2 + 1, "kind": p, "gain": i}
            for i, p in enumerate(kinds)
        ]
        visited, gains = response(jobs)
        np.testing.assert_array_equal(visited, [1, 0, 0, 0, 1, 1, 0, 1, 1, 0, 1, 0])
        np.testing.assert_array_equal(gains, [1, 0, 0, 0, 2, 3, 0, 5, 4, 0, 13, 0])
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            response(jobs[:-1])

    def test_equalized_signals(self):
        a = {"case": "a", "symmetry": "q", "price_at_admission": "10"}
        held = [
            (a, "early1"),
            (a, "early1"),
            (a, "late1"),
            ({**a, "price_at_admission": "11"}, "early1"),
        ]
        np.testing.assert_array_equal(
            pool(np.arange(1.0, 9.0).reshape(4, 2), held),
            [[2, 3], [2, 3], [5, 6], [7, 8]],
        )

    def test_clock_opportunity(self):
        records = {
            ("c", p, s): {"search4": int(i % 2 == j), "cap64": j}
            for i, s in enumerate(CLOCKS)
            for j, p in enumerate(["a", "b"])
        }
        scores = list(schedule_opportunity({"c": ["a", "b"]}, records))
        self.assertEqual([r["scope"] for r in scores], [2, 0])

    def test_calibration(self):
        rows = [
            {
                "observed": i,
                "probability": 0.75,
                "weight": 1 / (1 + i),
                "expected": 2 * i,
                "gain": i,
            }
            for i in (0, 1, 1)
        ]
        m = calibration(rows)
        self.assertAlmostEqual(m["brier"], 0.3125)
        self.assertAlmostEqual(m["gain_bias"], 0.5)
        self.assertAlmostEqual(m["rate"], 0.5)


if __name__ == "__main__":
    unittest.main()
