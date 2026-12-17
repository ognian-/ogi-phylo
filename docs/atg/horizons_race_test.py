"""Small-alignment tests for exact production identity, directed responses and grading."""

import itertools
import unittest

import numpy as np
from futures_tail_paths import neighbors, packed
from horizons_race_birth import classify, joiner, spr
from horizons_race_events import candidates, code, credits
from horizons_race_fast import price_function
from horizons_race_fit import group_weight, permute, reposition
from horizons_race_graph import graph, normalized, response, transport
from horizons_race_metrics import fractional, retrieval
from reversals_race_geometry import state_function


class Horizon(unittest.TestCase):
    def setUp(self):
        self.x = {
            "reference": "ACGTT",
            "leaves": dict(
                zip("abcde", ("AAAAC", "CGGTA", "TGACC", "TGGGT", "GGTCA"), strict=True)
            ),
        }
        self.tree = (("a", "b"), ("c", ("d", "e")))
        self.board = state_function(self.x)
        self.profiles = [self.board(self.tree)] * 17
        other = list(neighbors(self.tree))
        for t in (0, 1, 7, 10, 14, 15):
            self.profiles[t] = self.board(other[t % len(other)])

    def test_binary_partition(self):
        support = joiner(self.x)
        score = packed(self.x)
        trees = [*spr(self.tree)]
        by_spr = {support(t) for t in trees}
        self.assertTrue(all(support(t) in by_spr for t in neighbors(self.tree)))
        self.assertEqual(len({support(t) for t in neighbors(self.tree)}), 6)
        for t in trees:
            m = self.board(t)
            self.assertEqual(set(m), support(t))
            self.assertEqual(score(t), sum(int(c.sum()) for c in m.values()))
            self.assertEqual(support(t), support(t[::-1]))

    def test_rerooted_spr(self):
        reference = packed(self.x)
        directed = price_function(self.x)
        for tree in [self.tree, *neighbors(self.tree)]:
            self.assertEqual(list(directed(tree)), [reference(t) for t in spr(tree)])

    def test_roles(self):
        p, q, r, s = [(1, i) for i in (2, 4, 8, 16)]
        empty = [{} for _ in range(17)]
        for t, v in ((14, p), (0, p), (1, q), (6, r), (16, s), (14, s)):
            empty[t][v] = [0]
        self.assertEqual(
            candidates(empty), {p: "displaced", q: "alternative", r: "latent"}
        )
        self.assertEqual(classify(p, set(), {p: 0}, [[{p: -2}]], set()), "nnitie")
        self.assertEqual(classify(p, set(), {}, [[{p: -2}]], set()), "sprstrict")
        self.assertEqual(classify(p, set(), {}, [[]], {1, 2}), "both")
        self.assertEqual(classify(p, set(), {}, [[]], {1}), "one")

    def test_prices(self):
        p, q, r, s = [(1, i) for i in (2, 4, 8, 16)]
        outcome = credits(
            {p}, 16, [({q}, 16), ({q, r, s}, 12), ({p, q}, 11), ({p, r}, 9)], {q, r}
        )
        self.assertEqual(outcome["touch"], {code(q): 2, code(r): 2})
        self.assertEqual(outcome["credited"], {code(r): 4.0})
        self.assertEqual(outcome["unassigned"], 3.0)
        self.assertEqual(outcome["saving"], 7)
        self.assertEqual(outcome["gains"], [0, 4, 1, 2])
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            credits({p}, 16, [({q}, 17)], {q})
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            credits({p}, 16, [({p}, 15)], {q})

    def test_implicit_pair_operator(self):
        profiles = self.profiles
        incidence = graph(profiles, candidates(profiles))
        vector = np.asarray(
            [profile[p] for profile in profiles for p in sorted(profile)], float
        )
        explicit = np.column_stack(
            [
                vector[:, i] * vector[:, j]
                for i, j in itertools.combinations(range(5), 2)
            ]
        )
        np.testing.assert_allclose(incidence[3], normalized(explicit @ explicit.T))
        a, b, query = transport(incidence, "directed")
        np.testing.assert_allclose(transport(incidence, "reverse")[0], a.T)
        isolated = transport(incidence, "isolated")[0]
        self.assertFalse(isolated[incidence[0] >= 14].any())
        self.assertFalse(isolated[:, incidence[0] >= 14].any())
        r = (a.T + 0.6 * a.T @ a.T) @ b
        left, s, right = np.linalg.svd(r, full_matrices=False)
        np.testing.assert_allclose(
            response(a, b, query),
            query @ (left * (s / np.sqrt(0.35 + s * s))) @ right,
            atol=1e-12,
        )
        self.assertFalse(np.allclose(transport(incidence, "single")[0], a))

    def test_no_candidates(self):
        profiles = [self.profiles[2]] * 17
        g = graph(profiles, candidates(profiles))
        self.assertEqual(response(*transport(g, "directed")).shape, (0, 51))
        self.assertEqual(reposition([], 1).shape, (0, 51))
        x = np.arange(102).reshape(2, 51)
        self.assertTrue(np.array_equal(reposition(reposition(x, 1), 1), x))

    def test_group_mass_and_placebo(self):
        cases = [
            {"case": c, "seed": s}
            for c, s in zip("aaaab", [1, 1, 1, 2, 1], strict=True)
        ]
        np.testing.assert_allclose(group_weight(cases), [1 / 3, 1 / 3, 1 / 3, 1.0, 1.0])
        keys = ["a"] * 35 + ["b"] * 5
        p = permute(keys, np.arange(len(keys)))
        self.assertEqual(set(p[:32]), set(range(32)))
        self.assertEqual(set(p[32:35]), {32, 33, 34})
        self.assertEqual(set(p[35:]), set(range(35, 40)))

    def test_retrieval(self):
        self.assertEqual(
            fractional(
                np.array([1.0, 2.0, 2.0, 1.0]), np.array([3.0, 1.0, 0.0, 1.0]), 3
            ),
            3.0,
        )
        y = np.array([[0, 1, 0], [1, 0, 1]])
        r = retrieval(y, y, y, y)
        self.assertEqual(r[3], r[4])
        self.assertEqual(r[5], r[6])
        self.assertEqual(r[12], 0.0)
        flat = retrieval(y, y, y * 0.0, y * 0.0)
        self.assertEqual(flat[3] * 2, flat[4])
        self.assertEqual(flat[5], 2 * flat[6])


if __name__ == "__main__":
    unittest.main()
