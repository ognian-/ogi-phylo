"""Small independent checks on the physical mask, neutral scan and frozen decisions."""

import unittest
from itertools import product

import numpy as np
from construct_spectral_graph import Landscape
from construct_spectral_test import column
from phase_tie_repair import rooted
from resume_spectral_broad import neighbors, proposals
from resume_spectral_data import MENU
from resume_spectral_geometry import describe, evaluate, operator
from resume_spectral_grade import decision


class ForecastTests(unittest.TestCase):
    def test_operator(self):
        matrix = np.array([[4.0, 2.0, 0.0], [1.0, 0.0, 3.0], [0.0, 0.0, 0.0]])
        _, raw, spec, shuffle = operator(matrix)
        np.testing.assert_allclose(
            spec @ (0.25 * np.eye(3) + raw.T @ raw), raw, atol=1e-12
        )
        np.testing.assert_allclose(
            np.linalg.svd(spec, compute_uv=False),
            np.linalg.svd(shuffle, compute_uv=False),
            atol=1e-12,
        )
        first = np.array([1.0, 2.0, 3.0])
        for w in operator(matrix):
            observed = evaluate(w, first, matrix, matrix)
            invalid = np.where(matrix > 0, matrix, 10**6)
            self.assertEqual(observed, evaluate(w, first, invalid, matrix))
            self.assertLessEqual(observed[0], 5)

    def test_tie(self):
        entries = {("a", m, "test"): {"gain": 1} for m in MENU}
        self.assertEqual(decision(entries, {}, "a", "test", "gain"), MENU[0])

    def test_neutral_scan(self):
        tree = (("a", "b"), ("c", ("d", "e")))
        self.assertEqual(len(set(map(rooted, neighbors(tree)))), 6)
        for letters in product("AC", repeat=5):
            obs = dict(zip("abcde", letters, strict=True))
            graph = Landscape({"reference": "A", "leaves": obs})
            candidates = {}
            start = column(tree, "A", obs)
            for x in neighbors(tree):
                if column(x, "A", obs) != start:
                    continue
                for y in neighbors(x):
                    middle = column(y, "A", obs)
                    if middle >= start:
                        continue
                    choices = [z for z in neighbors(y) if column(z, "A", obs) < middle]
                    for end in choices or [y]:
                        candidates[rooted(end)] = column(end, "A", obs)
            chosen, info = proposals(graph, tree, set())
            self.assertEqual(info["distinct"], len(candidates))
            if candidates:
                self.assertEqual(chosen[2], min(candidates.values()))
                self.assertIsNone(proposals(graph, tree, set(candidates))[0])
            else:
                self.assertIsNone(chosen)

    def test_compatible_three(self):
        # The largest third gain is in a branch whose first gain is lower.
        class TinyGraph:
            def moves(self, t):
                return {
                    "a": {0: (5, "b"), 1: (1, "c")},
                    "b": {2: (1, "d")},
                    "c": {2: (2, "e")},
                    "d": {},
                    "e": {5: (9, "f")},
                }[t]

        for features in describe(TinyGraph(), "a").values():
            self.assertEqual(features[3:6], [5, 6, 12])
            self.assertEqual(features[6], 12)


if __name__ == "__main__":
    unittest.main()
