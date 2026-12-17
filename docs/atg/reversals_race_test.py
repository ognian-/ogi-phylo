"""Independent finite checks for cursor time, exact site products, reversals and accounting."""

import itertools
import unittest
from pathlib import Path
from unittest.mock import patch

import numpy as np
import reversals_race_geometry as geom
from futures_hold_grade import path
from futures_tail_paths import neighbors, packed
from reversals_race_controls import reversed_grams
from reversals_race_fit import estimate, evaluate, weight
from reversals_race_mix import combine
from reversals_race_trace import decompose, similarities

X = {
    "reference": "ACGTTA",
    "leaves": {
        "a": "TAGTGC",
        "b": "GTCGCT",
        "c": "CCGAGA",
        "d": "ATTACT",
        "e": "TAGTGC",
    },
}
T = ((("a", "b"), "c"), ("d", "e"))


class Geometry(unittest.TestCase):
    def setUp(self):
        self.state = geom.state_function(X)
        self.price = packed(X)
        self.trees = [T, *neighbors(T)]
        a = [self.state(t) for t in self.trees]
        self.h = [a, a[::-1], a[:3]]

    def test_reference(self):
        for tree in self.trees:
            prod = self.state(tree)
            self.assertEqual(len(prod), len(X["leaves"]))
            self.assertIn((0, 31), prod)
            self.assertEqual(sum(m.sum() for m in prod.values()), self.price(tree))

    def test_greedy_ties(self):
        for tree in self.trees:
            self.assertEqual(
                [self.price(t) for t in geom.greedy(tree, self.price)],
                path(tree, self.price),
            )

    def test_event_grams(self):
        parts, _, single = geom.grams(self.h)
        i, j = np.triu_indices(6, 1)
        pair = np.zeros((42, len(i)))
        flow = np.zeros((42, 6))
        t = 0
        for seq in self.h:
            for a, b in itertools.pairwise(seq):
                for key in a.keys() | b.keys():
                    index = 3 * t + (0 if key not in a else 1 if key not in b else 2)
                    for sign, state in [(1, a), (-1, b)]:
                        if key in state:
                            f = state[key]
                            pair[index] += sign * (f[i] & f[j])
                            flow[index] += sign * f
                t += 1
        np.testing.assert_array_equal(single, flow)
        np.testing.assert_array_equal(parts[2], pair @ pair.T)
        for k in parts:
            self.assertGreater(np.linalg.eigvalsh(k).min(), -1e-8)

    def test_structural_polarity(self):
        parts, _, _ = geom.grams(self.h)
        explicit, _, _ = geom.grams([s[::-1] for s in self.h])
        for a, b in zip(reversed_grams(parts), explicit, strict=True):
            np.testing.assert_array_equal(a, b)
        perm = geom.reversal()
        np.testing.assert_array_equal(perm[perm], np.arange(42))

    def test_history_direction(self):
        h = geom.arrow()
        self.assertAlmostEqual(h[7, 1], 0.36)
        self.assertEqual((h[1, 7], h[19, 1], h[37, 19]), (0, 0, 0))

    def test_graph_filter(self):
        op = geom.operator(geom.grams(self.h)[0])
        vals = np.linalg.eigvalsh(op)
        self.assertTrue(vals.min() > -1e-9 and vals.max() < 1)
        self.assertEqual(len(geom.readout(op)), 180)
        np.testing.assert_allclose(geom.readout(np.eye(42)), 0)

    def test_cosines(self):
        p, q = map(self.state, self.trees[:2])
        self.assertEqual(similarities(p, p, p), {"sites": "", "pairs": ""})
        for v in similarities(p, q, q).values():
            if v != "":
                self.assertAlmostEqual(v, 1.0)

    def test_probe_only(self):
        cost = self.price(T)

        def events(folder):
            idx = int(folder.name[-1])
            self.assertIn(folder.name, ["search-000000", "search-000001"])
            cursor = folder.parent / f"cursor-{idx:06d}.pb"
            return [
                {"event": "enrichment-job", "input_TOTAL": cost},
                {
                    "event": "cursor",
                    "path": str(cursor),
                    "index": idx,
                    "before": cost,
                    "after": cost,
                },
            ]

        with (
            patch.object(geom, "ledger", side_effect=events) as logs,
            patch.object(geom, "snapshot", return_value=(T, "fixed", cost)),
            patch.object(geom, "digest", return_value="pin"),
        ):
            files = []
            pair, paths, _, _, _ = geom.prefix(Path("trial"), X, files)
        self.assertEqual(logs.call_count, 2)
        self.assertNotIn(Path("trial/run/LEDGER.jsonl"), files)
        self.assertIsNone(geom.features(pair))
        self.assertEqual(len(paths[1]), 7)


class Learning(unittest.TestCase):
    def test_shared_mass(self):
        a, b = {"seed": 0, "case": "x"}, {"seed": 1, "case": "x"}
        np.testing.assert_allclose(weight([a, a, b]), [0.25, 0.25, 0.5])

    def test_flat_and_constant(self):
        x = np.ones((10, 7))
        y = np.arange(10)
        model = estimate(x, y, np.ones(10) * 0.1, 0.5)
        np.testing.assert_allclose(evaluate(model, x), 4.5)

    def test_chart_error(self):
        a = {
            "group": "base",
            "case": "x",
            "gap": 2,
            "local": 39,
            "final": 35,
            "predicted": 37,
            "projected": 35,
            "protected": 3,
            "external": 1,
        }
        b = {
            **a,
            "local": 34,
            "final": 34,
            "predicted": 33,
            "projected": 33,
            "protected": 0,
            "external": 0,
        }
        delta = decompose(a, b)
        self.assertEqual(
            (delta["target"], delta["local_error"], delta["error"]), (1, 1, -3)
        )
        with self.assertRaises(ValueError):
            decompose(a, {**b, "external": 1})

    def test_disagreement_only(self):
        for gap, other in itertools.product((0, 1, 2, -2), (0, 1)):
            data = {
                (1, m): {"method": m, "gap": gap, "choose": int(m != "greedy4")}
                for m in (
                    "greedy4",
                    "spectral",
                    "direct",
                    "shuffle",
                    "reverse",
                    "pair",
                    "single",
                )
            }
            data[1, "gains"] = {"method": "gains", "gap": gap, "choose": other}
            v = combine(data, [1])
            self.assertEqual(
                v[1, "vote_spectral"]["choose"], int(abs(gap) >= 2 and other)
            )


if __name__ == "__main__":
    unittest.main()
