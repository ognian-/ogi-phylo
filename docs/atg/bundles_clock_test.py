"""Small independent chronology, feature and decision checks."""

import unittest
from itertools import combinations

import numpy as np
from bundles_clock import forecast, group, neighbors, simulate, standardized
from bundles_clock_grade import brier, interval
from bundles_clock_independence import distribution
from bundles_clock_marginal import contrast
from foundry_time_factors import exact_pairs


def brute(a, b, g, h, gap, room):
    # Pay each operation once. Its gain is available only after it has published.
    history = ((0, 0), (1, 0), (0, 1), (0, 2), (1, 1), (1, 2))
    spend = 0
    best = [0, 0]
    received = set()
    for arm, j in history:
        trajectory = (a, b)[arm]
        spend += trajectory[j] - (trajectory[j - 1] if j else 0)
        if spend > room:
            break
        received.add((arm, j))
        best[arm] = max(best[arm], (g, h)[arm][j] - arm * gap)
    solo = max([0] + [v for k, v in zip(a, g, strict=True) if k <= room])
    return (
        max(best),
        (1, 0) in received,
        (1, 2) in received,
        best[1] > best[0],
        max(best) - solo,
        solo - best[0],
        max(best) - best[0],
    )


class TestClock(unittest.TestCase):
    def test_independent_breaks_common_effect(self):
        w = np.array([0.5, 0.5])
        work = np.array([[1, 2, 3], [3, 5, 7]])
        response = np.array([[1, 2, 3], [4, 5, 7]])
        y = distribution((work, work, response, response), w, 0, np.inf)
        self.assertEqual(y, {"joint": 0.0, "work_gain": 0.0, "branches": 1.0})

    def test_prediction_roundoff(self):
        y = np.array([0, 1])
        valid = brier(y, np.array([-1e-16, 1.0 + 4e-16]), "pair4", 32)
        self.assertEqual(valid["brier"], 0)
        with self.assertRaises(ValueError):
            brier(y, np.array([0, 1.001]), "pair4", 32)

    def test_calendar(self):
        rng = np.random.default_rng(42)
        shape = (100, 3)
        seq = tuple(rng.integers(1, 12, shape).cumsum(axis=1) for _ in range(4))
        for room in range(-1, 68):
            save, p, q, cross = simulate(*seq, 9, room)
            net, loss, extra, c = contrast(*seq, 9, room)
            ref = np.array([brute(*items, 9, room) for items in zip(*seq, strict=True)])
            np.testing.assert_array_equal(cross, c)
            np.testing.assert_array_equal(
                np.column_stack([save, p, q, cross, net, loss, extra]), ref
            )
            np.testing.assert_array_equal(net, extra - loss)

    def test_cost_of_delay(self):
        price = np.array([[4, 8, 12]])
        x = np.array([[1, 4, 9]])
        y = np.array([[3, 8, 14]])
        net, loss, extra, _ = contrast(price, price, x, y, 0, 8)
        self.assertEqual((net.item(), loss.item(), extra.item()), (-1, 3, 2))
        self.assertEqual(contrast(price, price, x, y, 0, 24)[0].item(), 5)
        self.assertFalse(simulate(price, price, x, y, 5, 24)[3][0])

    def test_threshold_after_distribution(self):
        work = np.array([[1, 2, 3], [7, 8, 9]])
        gain = np.array([[1, 2, 3], [7, 8, 9]])
        sample = simulate(work, work, gain, gain, 0, 3)[0]
        q = work.mean(axis=0, keepdims=True)
        self.assertEqual(sample.mean(), 1)
        self.assertEqual(simulate(q, q, q, q, 0, 3)[0].item(), 0)

    def test_gram(self):
        x = np.random.default_rng(4).normal(size=(15, 5))
        basis = np.column_stack(
            [x[:, i] * x[:, j] for i, j in combinations(range(5), 2)]
        )
        np.testing.assert_allclose(
            exact_pairs(x, x), 24 / 10 * basis @ basis.T, rtol=1e-10
        )

    def test_neighbors(self):
        indices, w = neighbors(np.ones(100))
        np.testing.assert_array_equal(indices, np.arange(64))
        np.testing.assert_array_equal(w, np.ones(64) / 64)
        x = np.array([[3, 5], [2, 5], [3, 4]])
        np.testing.assert_array_equal(
            standardized(x, 3), standardized(np.vstack([x, [[0, 30]]]), 3)[:3]
        )
        self.assertEqual(interval(np.ones(64))["lo"], 64)

    def test_prefix_order_and_no_held_labels(self):
        rows = []
        for i in range(4):
            rows.append(
                {
                    "case": "a",
                    "arm": "zcab"[i],
                    "score": 5 if i != 1 else 6,
                    "bootstrap": 4,
                    "work": 9,
                    "j1": i,
                    "j2": 0,
                    "verify_work": 1,
                    "producer_work": 2,
                    "chart_work": 3,
                    "nodes": 1,
                    "edges": 1,
                    "strict": 0,
                    "sum_gain": 0,
                    "max_gain": 0,
                    "paths": 1,
                    "paid": 1,
                    "blocks": [i, 2],
                    "labels": {
                        "history": [[i, 1, 1], [0, 2, 0], [1, 1, 1], [0, 0, 0]],
                        "gain": [0, 1, 1],
                        "work": [2, 3, 5],
                        "cpu": [1, 2],
                        "wall": [1, 2],
                    },
                }
            )
        self.assertEqual(group(rows)["a"], [2, 3, 0, 1])
        fresh = [{**r, "case": "b", "labels": None} for r in rows]
        p, q, d = forecast(rows, fresh)
        self.assertEqual(
            (p, q, d), forecast(rows, [{**r, "labels": object()} for r in fresh])
        )
        self.assertTrue(all(x["incumbent"] == "a" and x["parent"] != "a" for x in d))
        self.assertTrue(all(x["bill"] == 40 for x in q))
        self.assertEqual(d[0]["parent"], "b")


if __name__ == "__main__":
    unittest.main()
