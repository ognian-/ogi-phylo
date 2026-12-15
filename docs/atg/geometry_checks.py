"""Small independent checks for the geometry design. No archives required."""

import itertools
import unittest

import geometry_design as plan
import geometry_forecast as pilot
import numpy as np


def trees(leaves):
    """Enumerate all rooted binary hierarchies as lists of clades."""
    if len(leaves) == 1:
        yield [leaves]
    else:
        for i in range(len(leaves) - 1):
            for subset in itertools.combinations(sorted(leaves)[1:], i):
                left = set(subset) | {min(leaves)}
                for a, b in itertools.product(trees(left), trees(leaves - left)):
                    yield [leaves, *a, *b]


class GeometryChecks(unittest.TestCase):
    def test_grid(self):
        rows = list(plan.rows())
        self.assertEqual(len(set(rows)), len(rows))
        self.assertEqual(len(rows), 1658)
        for views, carrier, *_ in rows:
            if carrier == "hull":
                self.assertIn("physical", views.split("+"))
            if carrier == "residue":
                self.assertIn("proof", views.split("+"))

    def test_common_parent(self):
        def tree(bits, key):
            return pilot.charts.Literal(0, bits, key, (), 0)

        a, b = tree(0, b"A"), tree(3, b"B")
        np.testing.assert_array_equal(pilot.support([a, b]), [0, 3])
        np.testing.assert_array_equal(pilot.support([a, b], fold=True), [0, 1, 2, 3])
        np.testing.assert_array_equal(pilot.support([a, tree(3, b"A")]), [0, 1, 2, 3])
        # Every one of four possible tuples wins exactly one direction.
        vertices = pilot.BITS[:4, :2]
        directions = 2 * vertices - 1
        values = vertices @ directions.T
        deficit = values.max(0) - values[[0, 3]].max(0)
        np.testing.assert_array_equal(deficit, [0, 1, 1, 0])

    def test_spectral_filter(self):
        x = np.random.default_rng(7).normal(size=(11, 30))
        k, f = pilot.operators(x)
        np.testing.assert_allclose(
            f, np.linalg.solve(k + 0.1 * np.eye(len(k)), k), atol=1e-12
        )
        for expected, actual in zip(
            (k, f), pilot.operators(x[::-1, ::-1]), strict=True
        ):
            np.testing.assert_allclose(actual, expected[::-1, ::-1], atol=1e-12)
        for op in pilot.operators(np.ones_like(x)):
            np.testing.assert_array_equal(op, 0)

    def test_temporal_alignment(self):
        rng = np.random.default_rng(23)
        x = rng.random((3, 11, 45))
        gain = rng.random(11)
        before = pilot.representations(x, gain)
        x[0] = x[0, :, ::-1]
        after = pilot.representations(x, gain)
        for key in ("marginal", "linear", "spectrum", "past"):
            np.testing.assert_allclose(before[key], after[key], atol=1e-12)
        for key in ("time_linear", "time_spectrum"):
            self.assertFalse(np.allclose(before[key], after[key]))

    def test_consistency_factor(self):
        preferences = [("ab", "c"), ("ac", "d"), ("ad", "b")]
        rows = []
        for t in trees(set("abcd")):
            rows.append(
                [
                    int(not any(set(pair) <= side and c not in side for side in t))
                    for pair, c in preferences
                ]
            )
        self.assertEqual(len(rows), 15)
        for i, j in itertools.combinations(range(3), 2):
            self.assertEqual(min(row[i] + row[j] for row in rows), 0)
        self.assertEqual(min(map(sum, rows)), 1)

    def test_prime_power(self):
        def residual(q):
            return min(
                (2 * x + y - 2) % q + (2 * x + 3 * y - 4) % q
                for x, y in itertools.product(range(q), repeat=2)
            )

        for p in (2, 3, 5, 7, 11, 13, 17, 19):
            self.assertEqual(residual(p), 0)
        self.assertEqual(residual(4), 2)


if __name__ == "__main__":
    unittest.main()
