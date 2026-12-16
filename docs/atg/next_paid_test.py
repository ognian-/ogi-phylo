"""Small algebra, topology-order and intervention tests without any archives."""

import itertools
import unittest

import numpy as np

import frontier_trials as ft
import next_paid as f
import next_paid_grade as grade
import next_paid_menu as data
import next_paid_quartet as q
import response_intervene_bits as packed


class Quartet(unittest.TestCase):
    def test_support_measures_exact_edge_price(self):
        # A forced 0, forced 1, or both colors are available on an arm.
        for states in itertools.product((0, 1, None), repeat=4):
            masks = [(int(v == 0), int(v == 1)) for v in states]

            def outside(u, v, states=states):
                return sum(
                    int(z is not None and z != target)
                    for z, target in zip(states, (u, u, v, v), strict=True)
                )

            flat = min(outside(0, 0), outside(1, 1))
            old = min(outside(i, j) + (i != j) for i in (0, 1) for j in (0, 1))
            self.assertEqual(flat - old, q.support(*masks))

    def test_crossed_pair_orientation(self):
        # The first site is decisive when its exterior has the higher base.
        self.assertEqual(list(q.nominations(1, 2, 0, 1, "a", "b")), [("a", "b", 1)])
        self.assertEqual(list(q.nominations(1, 2, 0, 0, "a", "b")), [("b", "a", 2)])
        self.assertEqual(list(q.nominations(3, 0, 0, 0, "a", "b")), [("a", "b", 3)])
        self.assertEqual(list(q.nominations(1, 0, 2, 0, "a", "b")), [])

    def test_all_crossed_dna_votes(self):
        # Four arms have all four two-site haplotypes, one in the exterior.
        # Enumerate original 16-state backtrace candidates at width two.
        def distance(u, v):
            return int(u // 4 != v // 4) + int(u % 4 != v % 4)

        for (a, b), (c, d) in itertools.product(
            itertools.permutations(range(4), 2), repeat=2
        ):
            exterior = 4 * a + c
            arms = [4 * a + d, 4 * b + c, 4 * b + d]
            price, _, choice = min(
                (
                    1 + sum(min(distance(z, exterior), distance(z, n)) for z in arms),
                    (1 << exterior) | (1 << n),
                    n,
                )
                for n in range(16)
                if distance(n, exterior) == 1
            )
            self.assertEqual(price, 3)
            expected = 1 if choice // 4 != a else 2
            (vote,) = q.nominations(1, 2, 0, int(a > b), "a", "b")
            self.assertEqual(vote[2], expected)

    def test_only_first_eight_pairs(self):
        # A ninth later vote is outside the depth-zero cap.
        self.assertEqual(
            list(q.nominations(511, 512, 0, 0, "a", "b")), [("a", "b", 511)]
        )

    def test_binary_prices(self):
        x = ft.data("literal-7719309/test-010")
        words = np.array([[0, 37, 120, 255], [511, 0, 452, 305]])
        pure = packed.predict(x, words)
        probe = q.evaluate(x, words)
        np.testing.assert_array_equal(probe[:, :, 0], pure[:, :, 4])
        self.assertTrue((probe[:, :, 0] >= probe[:, :, 1]).all())
        self.assertTrue((probe[:, :, 1] >= probe[:, :, 2]).all())
        self.assertTrue((probe[:, :, 3] <= probe[:, :, 2]).all())
        self.assertTrue((probe[:, :, 4] >= probe[:, :, 2]).all())
        direct = data.features(x, words)
        np.testing.assert_array_equal(direct[:, :, :5], pure)
        np.testing.assert_array_equal(probe[0, 0], probe[1, 1])

    def test_prices_for_every_offer(self):
        x = ft.data("literal-7719307/test-017")
        calc = packed.packed(x)
        t = q.binary(ft.tree(x, 0, 7), calc)

        def price(tree):
            return calc(tree)[2] + calc(tree)[1].bit_count()

        offers = q.offers(t, calc, (1 << len(x["reference"])) - 1, q.high_refs(x))
        self.assertTrue(offers)
        for gain, where, choice in offers:
            self.assertEqual(gain, price(t) - price(q.replace(t, where, choice)))


class Forecast(unittest.TestCase):
    def test_orientation(self):
        x = np.array([[1.0, -2.0, 4.0], [-1.0, 0.0, 0.0]])
        d = np.array([-2, 0])
        np.testing.assert_equal(f.reversal_features(x, d), f.reversal_features(-x, -d))

    def test_flip_excludes_ties(self):
        x = np.arange(12)
        y = x[::-1].copy()
        self.assertTrue(grade.reversal(x, y).all())
        self.assertFalse(grade.reversal(x, y * 0).any())
        self.assertFalse(grade.reversal(x * 0, y).any())

    def test_common_donor_pair(self):
        # Two risky branches with opposite responses cover one another.
        w = np.full((64, 2), 0.5)
        end = np.full((64, 2, 12), 105.0)
        end[:, 0, 0] = end[:, 1, 1] = 91
        end[:, :, -1] = 95
        out = {"weights": w, **{m: end for m in f.METHODS}}
        for row in f.choices(out):
            self.assertEqual(row["single"], "hold")
            self.assertEqual((row["first"], row["second"]), ("0-packed", "0-split"))
            self.assertEqual(row["pair_price"], 91)

    def test_centered_contrasts(self):
        x = np.array([[-1.0, 2.0, 3.0], [1, 1, 1], [0.0, 0.0, 1.0]])
        y = np.array([[1.0, 2.0], [2.0, 4.0], [1.0, 0.0]])
        predict = f.fit(x, y, [1, 1, 1], 1)
        np.testing.assert_allclose(predict(-x), -predict(x))
        np.testing.assert_allclose(predict(x - x), 0)


if __name__ == "__main__":
    unittest.main()
