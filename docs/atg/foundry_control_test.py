"""Check the frozen founder controller and the views used in retrospective fits."""

import unittest
from pathlib import Path
from unittest.mock import patch

import numpy as np
from foundry_control import choose
from foundry_learn import FEATURES, crossfit, transitions


def state(*jobs, end=50, previous=None):
    rows = [
        {
            "case": "d",
            "method": "hybrid",
            "schedule": "early" + str(size),
            "parent": "p" + str(size),
            "gain": 2,
            "protect": 0.5,
            "p_win": 0.25,
            "p_reply": 0,
        }
        for size in (1, 5)
    ]
    return {
        "case": "d",
        "stage": len(jobs),
        "forecasts": rows,
        "history": [{"kind": k, "input_TOTAL": v} for k, v in jobs],
        "previous": previous,
        "score": end,
    }


class Control(unittest.TestCase):
    def test_strict_margin(self):
        s = state()
        short, full = s["forecasts"]
        short["gain"] = 3
        self.assertEqual(choose(s), (0, 5_000_000, "p5"))
        short["p_reply"] = 0.1
        self.assertEqual(choose(s), (0, 1_000_000, "p1"))
        short["p_win"] = 0.24
        full["gain"] = 0.5
        self.assertEqual(choose(s), (0, 5_000_000, None))
        full.update(gain=10, parent="ordinary")
        self.assertIsNone(choose(s)[2])

    def test_late_admission_once(self):
        s = state(("paths", 51), ("pure", 50))
        self.assertEqual(choose(s), (0, 5_000_000, "p5"))
        s["previous"] = "p1"
        self.assertEqual(choose(s), (0, 5_000_000, None))

    def test_reconstruct_jobs(self):
        self.assertEqual(
            choose(state(("paths", 52), ("pure", 52))), (5, 1_000_000, None)
        )
        self.assertEqual(
            choose(state(("pure", 52), ("paths", 52))), (1, 1_000_000, None)
        )
        self.assertEqual(
            choose(state(("pure", 52), ("paths", 51))), (0, 5_000_000, None)
        )
        with self.assertRaises(ValueError):
            choose(state(("pure", 52), ("paths", 53)))

    def test_invalid_inputs(self):
        for k, v in (
            ("case", "foreign"),
            ("gain", "nan"),
            ("protect", -1),
            ("p_reply", 1.02),
            ("schedule", "early5"),
        ):
            s = state()
            s["forecasts"][0][k] = v
            with self.assertRaises(ValueError):
                choose(s)
        with self.assertRaises(ValueError):
            choose(state(("pure", 51)))
        s = state()
        s["forecasts"].pop()
        with self.assertRaises(ValueError):
            choose(s)

    def test_held_group_uses_no_local_labels(self):
        x = np.arange(24).reshape(8, 3)
        y = x[:, ::2].copy()
        fold = np.repeat(np.arange(4), 2)
        for method in ("mean", "linear", "pairs"):
            expected = crossfit(x, y, fold, method)
            altered = y.copy()
            altered[fold == 2, 0] += 100
            new = crossfit(x, altered, fold, method)
            np.testing.assert_array_equal(new[fold == 2], expected[fold == 2])
            self.assertFalse(np.array_equal(new, expected))

    def test_prefix_stops_before_second_response(self):
        first = dict.fromkeys(FEATURES, 10)
        first.update(event="enrichment-job", kind="paths")
        second = dict(first, input_TOTAL=9)
        for update in ({"work": 0}, {"input_TOTAL": 8}):
            branches = [[first, second], [first, {**second, **update}]]
            with patch("foundry_learn.ledger", side_effect=branches):
                if "work" in update:
                    self.assertEqual(transitions(Path("unused"), "case")[-1], 9)
                else:
                    with self.assertRaises(ValueError):
                        transitions(Path("unused"), "case")


if __name__ == "__main__":
    unittest.main()
