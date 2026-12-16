"""Small checks for deterministic draws, optional no-donor treatment and timing contrasts."""

import unittest
from itertools import permutations

import numpy as np

from active_panel_clock import clock
from active_panel_contrasts import classify, contrasts, sign
from active_panel_gate import FIELDS, forecast
from active_panel_sample import draw, ticket


class DrawTests(unittest.TestCase):
    def test_seed(self):
        self.assertEqual(
            ticket("test-000", "p007"),
            "1b421b7eaeeb72aaa068d3e9f7178bf686a8ecb2634a505fb224ca5e25587533",
        )

    def test_uniform_rank(self):
        options = [("a", "p000"), ("a", "p001"), ("a", "p002"), ("b", "p001")]
        output = list(draw(options))
        for order in permutations(options):
            self.assertEqual(list(draw(order)), output)
        self.assertEqual(sum(r["sampled"] for r in output), 3)
        self.assertEqual(
            [r for r in output if r["case"] == "a"], list(draw(options[:3]))
        )
        with self.assertRaisesRegex(ValueError, "duplicate parent"):
            list(draw([*options, options[0]]))


class ClockTests(unittest.TestCase):
    def test_strict_and_tied_transition(self):
        names = (
            "pure0",
            "paid0",
            "repair0",
            "paid1",
            "repair1",
            "paths3",
            "regional0",
            "paid2",
        )
        steps = [
            {
                "generation": int(i == 7),
                "input_TOTAL": 12,
                "kind": name[:-1],
                "depth": int(name[-1]),
                "offers": int(i == 6),
            }
            for i, name in enumerate(names)
        ]
        clock("ordinary", steps)
        steps[7]["input_TOTAL"] = 11
        with self.assertRaisesRegex(ValueError, "plateau cursor"):
            clock("ordinary", steps)
        steps[7].update({"kind": "pure", "depth": 0})
        clock("ordinary", steps)
        steps[7]["input_TOTAL"] = 12
        with self.assertRaisesRegex(ValueError, "plateau cursor"):
            clock("ordinary", steps)


class ResponseTests(unittest.TestCase):
    def test_event(self):
        a = {"early1": 4, "late1": -2, "early5": -1, "late5": -4}
        y = contrasts(a)
        self.assertEqual(y["timing1"], 6)
        self.assertEqual(y["dose_early"], -5)
        self.assertEqual(y["interaction"], -3)
        self.assertEqual(y["interaction"], y["dose_early"] - y["dose_late"])
        pair = ("early1", "late1")
        self.assertEqual(classify(y, y, pair), {"flips": 1, "predicted": 1, "hits": 1})
        self.assertEqual(classify(y, {k: -v for k, v in y.items()}, pair)["hits"], 0)
        self.assertEqual(sign(-1e-8), 0)

    def test_founding_weight(self):
        x = [{**dict.fromkeys(FIELDS, 0), "case": k} for k in ("a", "b", "b")]
        estimates = forecast(x, np.array([[1, -4], [7, 2], [7, 2]]), x)
        np.testing.assert_array_equal(estimates, np.array([[4, -1]] * 3))


if __name__ == "__main__":
    unittest.main()
