"""Check feature chronology and exact fixed-point cursor scoring."""

import unittest
from unittest.mock import patch

import numpy as np
from futures_tail_fit import SCALE, coefficients, features, probe
from futures_tail_grade import decision, predict, quotes


class TailDecision(unittest.TestCase):
    def setUp(self):
        self.pair = [
            (100, [[1, 2, 3, 4, 5], [6, 7, 8, 9, 10]]),
            (98, [[2, 0, 9, 8, 4], [1, 1, 1, 1, 1]]),
        ]

    def test_feature_order(self):
        self.assertEqual(
            list(features(self.pair)), [2, -1, 5, 2, 6, -6, 7, -4, 8, 1, 9]
        )
        np.testing.assert_array_equal(features(self.pair[::-1]), -features(self.pair))

    def test_difference_before_clip(self):
        a, b = self.pair
        price = 10**14
        pair = [(price + 6, a[1]), (price, b[1])]
        self.assertEqual(features(pair)[0], 6)
        pair[1] = (1, b[1])
        self.assertEqual(features(pair)[0], SCALE)
        self.assertEqual(features(pair[::-1])[0], -SCALE)

    def test_missing_and_tied_probes(self):
        pair = self.pair
        self.assertEqual(decision(pair, 0), 1)
        pair[0] = (98, pair[0][1][:1])
        self.assertIsNone(features(pair))
        self.assertEqual(predict("v1,2" + ",1" * 11, features(pair)), 0)
        self.assertEqual(decision(pair, 0), 0)

    def test_advantage_and_gain(self):
        values = quotes(self.pair, {"test": "v1,-12" + ",1" * 11}, "case")
        self.assertEqual(values["price"], 2 * SCALE)
        self.assertEqual(values["gain"], -2 * SCALE)
        self.assertEqual(values["test"], -12 + sum(features(self.pair)))
        self.assertEqual(decision(self.pair, values["gain"]), 0)

    def test_zero_residual_retains_observed_margin(self):
        x = np.tile(features(self.pair), (64, 1))
        x[:, 0] = np.arange(64) - 32
        self.assertEqual(coefficients(x, x[:, 0], 11), "v1,0,1000000" + ",0" * 10)
        self.assertEqual(
            coefficients(x, x[:, 0] - 3, 3), "v1,-3000000,1000000" + ",0" * 10
        )

    def test_observations_stop_after_second_slice(self):
        turns = [
            {
                "event": "search",
                "dir": f"search-{i:06d}",
                "cursor": i,
                "cursor_gain": 3,
                "cursor_after": 15 + i,
            }
            for i in range(3)
        ]

        def prior(p):
            if p.name == "run":
                return turns
            if p.name == "search-000002":
                raise AssertionError("future observation")
            i = int(p.name[-1])
            return [
                {"event": "enrichment-job", "input_TOTAL": 18 + i},
                {"event": "cursor", "index": i, "before": 18 + i, "after": 17 + i},
                {"event": "enrichment-job", "input_TOTAL": 17 + i},
                {"event": "cursor", "index": i, "before": 17 + i, "after": 15 + i},
            ]

        with patch("futures_tail_fit.ledger", side_effect=prior):
            self.assertEqual(list(features(probe("."))), [-1] + [0] * 10)
            turns[0]["cursor"] = 1
            with self.assertRaises(ValueError):
                probe(".")


if __name__ == "__main__":
    unittest.main()
