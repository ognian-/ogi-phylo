"""Causal signed steering tests, including malformed or diverging prefix histories."""

import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import numpy as np
import reversals_steer_review as forecasts
from reversals_steer_grade import opens, triple
from reversals_steer_open import predict
from reversals_steer_review import code, review


class Decisions(unittest.TestCase):
    def test_population(self):
        x = np.ones((8, 4))
        prices = np.arange(8)
        np.testing.assert_allclose(predict(x, prices, np.ones((3, 4))), 3.5)
        x[:, 2] = prices
        values = predict(x, prices, x)
        self.assertTrue(np.all(np.diff(values) > 0))
        self.assertAlmostEqual(values.mean(), prices.mean())
        np.testing.assert_allclose(predict(x, -prices, x), -values)

    def test_buying(self):
        vote = {"positive": "1", "buy_profit": "0", "buy_survival": "1"}
        self.assertTrue(opens(vote, "positive"))
        self.assertFalse(opens(vote, "profit"))
        self.assertTrue(opens(vote, "survival"))
        self.assertFalse(opens(vote, "never"))
        self.assertTrue(opens(vote, "always"))

    def test_paired_savings(self):
        prices = np.array([9, 10, 7, 10])
        control = np.array([10, 8, 11, 10])
        result = triple(prices, control, np.tile(np.arange(4), (5, 1)))
        self.assertEqual(result["wins"], 2)
        self.assertEqual(result["losses"], 1)
        self.assertEqual(result["saving"], 3)
        self.assertEqual(result["gross"], 5)
        self.assertEqual(result["harm"], 2)
        self.assertEqual(result["lo"], result["hi"])

    def sample(self, k, diverge=False, clipped=False):
        def read(run, order):
            self.assertIn(len(order), (2, 2 + k))
            self.assertTrue(run.parent.name.startswith(order))
            history = list(order)
            if diverge and run.parent.name == code(k, 0, 1):
                history[-1] = "1"
            if clipped:
                history = history[:2]
            # Start on 0, return to 1 after the second observation.
            return [(100 - len(history), [], None), (104, [], None)], history

        def choose(latest, _key, _models):
            return {"local": (0, -5) if latest[0][0] == 98 else (1, 5)}

        with (
            tempfile.TemporaryDirectory() as root,
            patch.object(forecasts, "prefix", read),
            patch.object(forecasts, "alternatives", choose),
        ):
            [(result, _, _)] = list(review(("base", "case"), Path(root), {}, k))
        return result

    def test_switch(self):
        for k in (1, 3):
            result = self.sample(k)
            self.assertEqual(result["fixed"], code(k, 0, 0))
            self.assertEqual(result["adaptive"], code(k, 0, 1))

    def test_no_review(self):
        result = self.sample(3, clipped=True)
        self.assertEqual(result["reviewed"], 0)
        self.assertEqual(result["fixed"], result["adaptive"])

    def test_mismatch(self):
        with self.assertRaisesRegex(ValueError, "divergent prefix"):
            self.sample(1, diverge=True)


if __name__ == "__main__":
    unittest.main()
