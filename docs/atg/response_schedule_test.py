"""Allocation and tamper checks requiring no archived branches."""

import unittest
from copy import deepcopy

from response_schedule import dispatch
from response_schedule_grade import contrast, reconcile, summary
from response_schedule_lock import ALL, CONTROLS, GATE, costs, queue, tariff


class SchedulingTest(unittest.TestCase):
    def setUp(self):
        self.offer = {
            "case": "demo",
            "queue": dict.fromkeys(CONTROLS, ALL),
            "forecast_ns": dict.fromkeys(CONTROLS, 80),
        }
        self.slate = {
            a: {
                "score": 100 - i,
                "work": 8_000_000,
                "check_cpu": 0.96,
                "solve_cpu": 1,
                "floor": 5 + i if i % 2 else "",
            }
            for i, a in enumerate(ALL)
        }

    def test_group_before_pricing_and_reserve(self):
        order = list("abcde")
        prices = dict(zip(order, [7, 6, 5, 4, 3], strict=True))
        # Equal multisets with different donor alignment are distinct.
        labels = dict(zip(order, [(1, 2), (2, 1), (1, 2), (3, 3), (2, 1)], strict=True))
        self.assertEqual(queue(order, labels, prices), list("abd"))
        self.assertEqual(queue(order, labels, prices, True), list("ced"))
        self.assertEqual(queue(order, labels, prices, True, True), list("cedab"))

    def test_price_before_admission(self):
        self.assertEqual([tariff(x) for x in (0, 1, 80, 81)], [0, 1, 1, 2])
        self.assertEqual(
            costs(
                [{"candidate_id": ALL[0], "verify_work": "7500000", "work": "9500000"}]
            )[ALL[0]],
            9_000_000,
        )

    def test_dispatch_only_selected_actions(self):
        requested = []

        def fetch(a, *_):
            requested.append(a)
            return self.slate[a]

        events, results = dispatch(self.offer, fetch)
        self.assertEqual(requested, ALL[:6])
        self.assertEqual(list(results), requested)
        owners, ledger = reconcile(
            self.offer, self.slate, {"events": events, "requests": requested}
        )
        self.assertEqual(list(owners), requested)
        for policy in CONTROLS:
            for mode, count in (("joint", 3), ("short", 2), ("native", 4), ("long", 6)):
                steps = ledger[policy, mode]
                self.assertEqual(len(steps), count)
                self.assertEqual(
                    steps[-1]["after"],
                    1 + count * (20_000_000 if mode == "joint" else 8_000_000),
                )
        self.offer["forecast_ns"] = dict.fromkeys(CONTROLS, 0)
        _, free = dispatch(self.offer, lambda a, *_: self.slate[a])
        self.assertEqual(list(free), ALL[:7])

    def test_wrong_budget_early_stop_and_unlogged_action(self):
        events, results = dispatch(self.offer, lambda a, *_: self.slate[a])
        book = {"events": events, "requests": list(results)}
        for key in ("before", "bill", "after", "index"):
            with self.subTest(key=key), self.assertRaises(ValueError):
                bad = deepcopy(book)
                bad["events"][0][key] += 1
                reconcile(self.offer, self.slate, bad)
        with self.assertRaises(ValueError):
            reconcile(self.offer, self.slate, {**book, "events": events[:-1]})
        with self.assertRaises(ValueError):
            reconcile(self.offer, self.slate, {**book, "requests": ALL})

    def test_invalid_budget_or_repeated_action(self):
        for cost in (0, GATE + 1):
            with self.assertRaises(ValueError):
                dispatch(
                    self.offer, lambda *_args, cost=cost: {"work": cost, "check_cpu": 0}
                )
        with self.assertRaises(ValueError):
            dispatch(self.offer, lambda *_: {"work": GATE, "check_cpu": 12})
        self.offer["queue"]["full"] = [ALL[0], ALL[0]]
        with self.assertRaises(ValueError):
            dispatch(self.offer, lambda a, *_: self.slate[a])

    def test_score_and_bound_owned_separately(self):
        row = summary("oracle", self.offer, self.slate, "joint", "response", ALL[:3])
        self.assertEqual(
            (row["selected"], row["score"], row["floor"], row["loss"]),
            (ALL[2], 98, 6, 9),
        )
        control = summary("oracle", self.offer, self.slate, "joint", "full", ALL[:2])
        comparison = contrast([row], [control])
        self.assertEqual(
            (comparison["saved"], comparison["lo"], comparison["hi"]), (1, 1, 1)
        )


class TerminalTest(unittest.TestCase):
    def test_exact_common_donor_cover(self):
        from itertools import combinations

        import numpy as np

        from response_schedule_envelope import cover, order

        labels = [0, 1, 2, 3]
        scores = np.array([[0, 1, 3, 0], [1, 1, 0, 1], [1, 0, 1, 1]])
        cost = [100, 2, 3, 4]
        self.assertEqual(cover(labels, scores, cost), (1, 2, 3))
        rng = np.random.default_rng(907)
        for _ in range(25):
            matrix = rng.integers(0, 4, (6, 4))
            value = matrix.min(1)
            candidates = [
                (sum(cost[k] for k in subset), subset)
                for size in range(1, len(labels) + 1)
                for subset in combinations(labels, size)
                if np.array_equal(matrix[:, subset].min(1), value)
            ]
            self.assertEqual(cover(labels, matrix, cost), min(candidates)[1])
            for mode in ("marginal", "per_work", "cover"):
                picks = order(labels, np.full(6, 1 / 6), matrix, cost, mode)
                self.assertTrue(np.array_equal(matrix[:, picks].min(1), value))

    def test_marginal_complement_precedes_duplicate(self):
        import numpy as np

        from response_schedule_envelope import order

        values = np.array([[0, 0, 6], [4, 5, 0]])
        data = ([0, 1, 2], np.array([0.5, 0.5]), values, [1, 1, 1])
        self.assertEqual(order(*data, "mean"), [0, 1, 2])
        self.assertEqual(order(*data, "marginal"), [0, 2])


if __name__ == "__main__":
    unittest.main()
