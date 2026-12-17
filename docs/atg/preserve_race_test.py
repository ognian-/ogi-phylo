"""Finite-calendar, masked history and one-step policy checks."""

import unittest
from unittest.mock import patch

import numpy as np
from preserve_race_grade import schedules
from preserve_race_live import policy, quote
from preserve_race_model import (
    ARMS,
    CAPS,
    apply,
    calendar,
    label,
    predict,
    requests,
    settlement,
)
from preserve_race_validate import interval

CASE = "test-000"


def feature(score=10, work=10):
    return {
        "start": 25,
        "bootstrap": 1,
        "score": score,
        "work": work,
        "verify_work": 2,
        "chart_work": 3,
        "paid": 1,
        "blocks": [0, 1, 2],
        "j1": 3,
        "j2": 0,
        "max_gain": 1,
        "strict": 2,
        "sum_gain": 2,
        "nodes": 10,
        "edges": 11,
    }


def trajectories():
    h = {}
    features = {}
    for arm, price in zip(ARMS, (10, 12, 8, 7), strict=True):
        h[CASE, arm, "step0"] = [(2, 25), (8, price + 1), (10, price)]
        h[CASE, arm, "step2"] = [(2, price), (5, price - 1)]
        h[CASE, arm, "tail4"] = [(2, price - 1), (5, price - 2), (8, price - 3)]
        features[CASE, arm] = feature(price)
    return features, h


class TestRace(unittest.TestCase):
    def test_deadline(self):
        _, h = trajectories()
        jobs = calendar("shared", "compensation")
        self.assertEqual(
            [settlement(h, CASE, r, 10, jobs) for r in (4, 5, 10, 14, 15, 17, 18, 22)],
            [10, 9, 9, 9, 8, 8, 7, 7],
        )
        self.assertEqual(settlement(h, CASE, 13, 10, calendar("shared")), 7)

    def test_price_gain_and_lost_leader(self):
        features, h = trajectories()
        row = {
            "depth": 2,
            "leader": "shared",
            "action": "retain",
            "room": 13,
            "arm": "compensation",
        }
        self.assertEqual(label(h, CASE, features, row), (-2, 10, 1, 7, 9))
        # A late purchase loses the incumbent's next improvement.
        row.update(depth=1, action="open")
        self.assertEqual(label(h, CASE, features, row), (-3, 10, 1, 7, 10))
        row.update(depth=2, arm="none", room=100)
        self.assertEqual(label(h, CASE, features, row), (2, 10, 1, 7, 5))

    def test_order_and_delayed_value(self):
        features, h = trajectories()
        seq = schedules(features, h, CASE, 256)
        self.assertEqual([x["lead"] for x in seq], [7, 7, 5, 4])
        self.assertEqual((seq[0]["delayed"], seq[0]["one"], seq[0]["later"]), (1, 0, 3))
        with self.assertRaises(ValueError):
            list(requests(CASE, {"compensation": feature()}, 1, 256))

    def test_first_seat(self):
        trapped = object()
        self.assertEqual(
            policy(None, CASE, 256, "residual", [], 1, trapped)["arm"], "shared"
        )
        first = {"shared": feature()}
        self.assertEqual(
            quote(CASE, 256, "price", first, 1, trapped)["arm"], "compensation"
        )
        self.assertEqual(
            quote(CASE, 256, "fixed", first, 1, trapped)["arm"], "compensation"
        )
        x = quote(CASE, 256, "residual", first, 270 * 10**6, [])
        self.assertEqual(
            (x["action"], x["incumbent"], x["parent"]), ("continue", "shared", "")
        )

    def test_retention_and_fixed_order(self):
        paid = {"shared": feature(12), "compensation": feature(9)}
        with patch(
            "preserve_race_live.apply",
            return_value=[
                {
                    "arm": "shared",
                    "gain": 1.5,
                    "method": "linear",
                    "buy": 1,
                    "action": "retain",
                }
            ],
        ):
            got = quote(CASE, 256, "linear", paid, 1, None)
        self.assertEqual((got["incumbent"], got["parent"]), ("compensation", "shared"))
        fixed = quote(CASE, 256, "fixed", paid, 1, None)
        self.assertEqual(
            (fixed["incumbent"], fixed["parent"]), ("shared", "compensation")
        )

    def test_unseen_rows(self):
        rng = np.random.default_rng(42)
        train = [
            {"case": str(i % 4), "x": rng.normal(size=7), "y": rng.normal(size=3)}
            for i in range(32)
        ]
        test = [{"x": rng.normal(size=7), "y": object()}]
        a = predict(train, test)
        b = predict(train, [*test, {"x": rng.normal(size=7) * 1e5}])
        for method in a:
            np.testing.assert_allclose(a[method], b[method][:1], rtol=0, atol=1e-10)
        self.assertTrue(any(abs((a["shuffle"] - a["residual"]).ravel()) > 1e-4))

    def test_gates(self):
        test = [{"case": CASE, "action": "open", "room": 100, "x": [0]}] * 4
        predictions = np.array(
            [
                [g, np.log1p(t / 1e6), p]
                for g, t, p in ((1, 60, 1), (1, 60, 0.49), (0, 60, 1), (1, 110, 1))
            ]
        )
        with patch(
            "preserve_race_model.predict", side_effect=[{"linear": predictions}, {}]
        ):
            result = apply([], test)
        self.assertEqual([x["buy"] for x in result], [1, 0, 0, 0])
        self.assertEqual(interval(np.ones(64))["lo"], 64)

    def test_affordability_mask(self):
        active = {"shared": feature(work=75 * 10**6)}
        for cap in CAPS:
            votes = list(requests(CASE, active, 1, cap))
            self.assertEqual(len(votes), int(cap > 75))


if __name__ == "__main__":
    unittest.main()
