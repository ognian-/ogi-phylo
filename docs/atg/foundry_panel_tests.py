"""Small deterministic tests for checkpoint accounting and intervention order."""

import unittest

from foundry_panel_audit import clock
from foundry_panel_grade import WORK, grade
from foundry_panel_runs import EXPOSE, fixed


class Tests(unittest.TestCase):
    def test_orders(self):
        for arm, positions in zip(
            EXPOSE, ([0, "off"] * 2, ["off", 0] * 2), strict=True
        ):
            for i, after in enumerate(positions):
                self.assertEqual(fixed(arm, i), (after, 5000000, 1, None, []))
        self.assertEqual(fixed("wide", 2), (0, 5000000, 2, None, []))

    def test_reset(self):
        initial = {
            "kind": "paths",
            "depth": 3,
            "generation": 0,
            "pair": 1,
            "admitted": 1,
            "gain": 0,
        }
        new = {**initial, "generation": 1}
        clock(0, [initial, {**new, "kind": "pure", "depth": 0}])
        clock(0, [{**initial, "gain": 1}, new])
        with self.assertRaises(ValueError):
            clock(0, [initial, new])

    def test_published(self):
        source = {
            "case": "toy",
            "admission": 100,
            "work": 2000000,
            "solve_cpu": 0,
            "check_cpu": 0,
            "floor": 70,
        }
        segments = []
        jobs = {}
        states = {}
        for name, offset, cost, before, prices in (
            ("step0", 0, 20000000, 100, [98, 96]),
            ("step2", 2, 22000000, 96, [95, 94]),
            ("tail4", 4, 40000000, 94, [91, 90, 88, 86]),
        ):
            segments.append(
                {
                    **dict.fromkeys(WORK, 0),
                    "stage": offset,
                    "segment": name,
                    "folder": name,
                    "before": before,
                    "admission": before,
                    "score": prices[-1],
                    "count": len(prices),
                    "parent": "",
                    "after": "0",
                    "cap": 5000000,
                    "lower": 68,
                    "producer_work": cost,
                    "work": cost,
                    "solve_cpu": 1,
                    "check_cpu": 1,
                }
            )
            states[name] = [
                {"price": prices[i - 1], "jobs": i, "work": cost * i // len(prices)}
                for i in range(2, len(prices) + 1, 2)
            ]
            jobs[name] = [
                {
                    "kind": "paths",
                    "end": p,
                    "gain": (prices[i - 1] if i else before) - p,
                }
                for i, p in enumerate(prices)
            ]
        outcome = grade(source, "greedy", "greedy", 1, segments, states, jobs)
        self.assertEqual(outcome["score64"], 90)
        self.assertEqual(outcome["funded64"], 94)
        self.assertEqual(outcome["full64"], 96)
        self.assertEqual(outcome["score"], 86)
        self.assertEqual(outcome["floor"], 70)
        segments[0]["producer_work"] -= 1
        with self.assertRaises(ValueError):
            grade(source, "greedy", "greedy", 1, segments, states, jobs)


if __name__ == "__main__":
    unittest.main()
