"""Small operator and grading fixtures. No historical archive needed."""

import unittest

import numpy as np

import adapt_spectrum as model
import adapt_spectrum_grade as grade
import adapt_spectrum_word as word
from adapt_spectrum import I, J, N


class Geometry(unittest.TestCase):
    def setUp(self):
        self.w = np.r_[np.full(30, 1 / 60), np.full(20, 1 / 40)]
        self.c = np.random.default_rng(451).integers(4, size=(50, N))
        self.c[:, 1] = self.c[:, 0]
        self.path = np.array(
            [
                [42, 36, 33, 30, 30],
                [43, 34, 32, 31, 31],
                [40, 36, 30, 30, 29],
                [39, 34, 32, 29, 25],
            ]
        )
        self.p = self.path[self.c]
        self.chart = np.zeros((N - 1, 24))

    def test_exact_mass_shuffle(self):
        p, c = model.shuffled(self.w, self.p, self.c)
        self.assertFalse(np.array_equal(c, self.c))
        np.testing.assert_array_equal(c[:, 1], c[:, 0])
        np.testing.assert_array_equal(self.path[c], p)
        for group in np.unique(self.w):
            band = self.w == group
            np.testing.assert_array_equal(
                np.sort(c[band], axis=0), np.sort(self.c[band], axis=0)
            )

    def test_pair_readout(self):
        _, mean, prob, pair = model.features(self.w, self.p, self.c, self.chart)
        value = self.p[:, -1, -1, None] - self.p[:, :, -1]
        np.testing.assert_allclose(mean, self.w @ value)
        np.testing.assert_allclose(prob, self.w @ (value > 0))
        np.testing.assert_allclose(pair, self.w @ np.maximum(value[:, I], value[:, J]))
        self.assertTrue((pair + 1e-10 >= np.maximum(mean[I], mean[J])).all())
        self.assertAlmostEqual(pair[0], mean[0])

    def test_trajectory_alias(self):
        raw, filtered = model.geometry(self.w, self.p, self.c, np.arange(N))
        for a, pairs in (raw, filtered):
            np.testing.assert_allclose(a[0], a[1], atol=1e-8)
            np.testing.assert_allclose(pairs[0, 1::2], 0, atol=1e-8)
        bad = self.p.copy()
        bad[0, 0, -1] += 1
        with self.assertRaises(ValueError):
            word.rows(self.w, bad, self.c, self.c)

    def test_no_variation(self):
        raw, filtered = model.geometry(self.w, self.p * 0, self.c * 0, np.arange(N))
        for a, pairs in (raw, filtered):
            self.assertTrue(np.isfinite(a).all())
            np.testing.assert_allclose(pairs[:, 1::2], 0, atol=1e-8)
        coeff = word.fit([np.zeros((4, 2))], np.zeros((1, N)), [0], [self.c])
        np.testing.assert_equal(coeff, [0, 0])

    def test_order_effect(self):
        _, c = model.shuffled(self.w, self.p, self.c)
        raw, rank = word.operators(self.path, self.w, self.c)
        shuffled, other = word.operators(self.path, self.w, c)
        # Within-action distributions stay fixed. Only the across-action
        # joint donor covariance is shuffled.
        np.testing.assert_allclose(raw[:, :5], shuffled[:, :5], atol=1e-10)
        np.testing.assert_allclose(rank[:, :5], other[:, :5], atol=1e-10)
        self.assertGreater(np.linalg.norm(raw[:, 5:] - shuffled[:, 5:]), 0.01)

    def test_historical_only(self):
        rng = np.random.default_rng(1904)
        matrix = rng.normal(size=(model.TR + 4, 3, 7))
        y = rng.normal(size=(12, 3, 1))
        first = model.ridge([matrix], y)
        matrix[20:40] += 10
        matrix[-1] += 100
        second = model.ridge([matrix], y)
        np.testing.assert_allclose(first[:-1], second[:-1])
        self.assertFalse(np.allclose(first[-1], second[-1]))


class Tie(unittest.TestCase):
    def test_existing_frontier_slot(self):
        import adapt_spectrum_ties as ties
        import frontier_trials as ft
        from geo_hull import Messages

        bank = Messages(ft.data("literal-7719309/test-031"))
        profile = ties.profile_lookup(bank)
        self.assertEqual(profile(65)[0], profile(69)[0])
        self.assertNotEqual(profile(5)[0], profile(69)[0])
        self.assertEqual((profile(65)[1], profile(69)[1]), (315, 313))
        self.assertEqual(bank.cost[0, 5], bank.cost[0, 69])


class Grade(unittest.TestCase):
    def test_repeated_forecast_does_not_buy_replay(self):
        n = 4
        totals = np.repeat(np.arange(N)[None], n, axis=0)
        data = {
            k: totals
            for k in ("arrival", "action", "search1", "search2", "search3", "search4")
        }
        data.update(
            dict.fromkeys(
                ("work", "proof_work", "verify_work", "producer_work", "cpu"),
                np.ones_like(totals),
            )
        )
        data["floor"] = totals * 0
        proxy = {
            "scores": np.broadcast_to(totals[:, None, :, None], (n, 50, N, 5)),
            "codes": np.broadcast_to(totals[:, None, :], (n, 50, N)),
        }
        truth = grade.labels(data, proxy)
        gain = truth["gain"]
        f = {
            "oracle_law_" + k: v
            for k, v in (
                ("gain", gain),
                ("prob", truth["win"].astype(float)),
                ("pair", truth["pair"]),
                ("correction", gain * 0),
            )
        }
        metrics = grade.metrics(f, "oracle", "law", data, truth)
        for k in (
            "pair_regret",
            "single_regret",
            "gain_mse",
            "pair_excess_mse",
            "brier",
        ):
            np.testing.assert_equal(metrics[k], 0)
        np.testing.assert_equal(metrics["pair_work"], 2)
        np.testing.assert_equal(metrics["single_work"], 1)


if __name__ == "__main__":
    unittest.main()
