"""Small signed examples for threshold, closure and exact deletion checks."""

import unittest
from contextlib import redirect_stdout
from io import StringIO

import numpy as np
from bundles_cap import backoff, next_target, price, validate
from bundles_cap_branch import D, rounded
from bundles_cap_closure import closure
from bundles_cap_delete import UNIT, check, lift
from bundles_cap_prune import shrink
from bundles_cap_singles import singles
from construct_records_bank import Bank
from foundry_face import Game
from scipy.sparse import csr_matrix


def toy():
    return Game(
        Bank(
            2,
            7,
            csr_matrix([[1, 1], [1, 0], [0, 2], [0, 1]]),
            np.array([2, 1, 4, 1]),
            {},
        )
    )


class GameTests(unittest.TestCase):
    def test_exact_cap_and_backoff(self):
        self.assertEqual(next_target(42.0), 42)
        self.assertEqual(next_target(42.0 + 1e-10), 42)
        self.assertEqual(next_target(42.25), 43)
        self.assertEqual(list(backoff(42.0, 42.0)), [42.0])
        self.assertEqual(list(backoff(42.5, 43, depth=2)), [43, 42.75, 42.625, 42.5])

    def test_joint_dual_divided_by_cost_price(self):
        g = toy()
        p, _x, m = price(g, [0], [2, 1], 9.0, batch=1)
        self.assertAlmostEqual(p["margin"], 0.5, places=6)
        self.assertAlmostEqual(p["lag"], 0.5, places=6)
        self.assertAlmostEqual(p["forecast"], 10.0)
        self.assertAlmostEqual(g.bank.base + m @ g.b / p["lag"], 10.0)
        self.assertAlmostEqual(max(g.bank.rows.T @ m / p["lag"]), 1.0)
        self.assertEqual(p["new"], [1, 2])
        self.assertGreaterEqual(p["scans"], 3)
        self.assertAlmostEqual(price(g, [0], [1, 2], 9.5)[0]["margin"], 0.25, places=6)
        self.assertEqual(price(g, [0], [1, 2], 10.0)[0]["new"], [])

    def test_nonintegral_budget(self):
        g = Game(Bank(1, 0, csr_matrix([[5], [4]]), np.array([14, 13]), {}))
        old = price(g, [0], [])[0]["objective"]
        self.assertAlmostEqual(old, 2.8)
        f, _x, _m = price(g, [0], [1], next_target(old))
        self.assertAlmostEqual(f["forecast"], 3.25)
        self.assertAlmostEqual(f["lag"], 1.0)

    def test_signed_columns_and_grouping(self):
        g = Game(
            Bank(2, 0, csr_matrix([[1, 1, -1, -1], [0, 0, 1, 0]]), np.array([0, 2]), {})
        )
        self.assertEqual(g.reps.tolist(), [0, 2])
        f, _x, _m = price(g, [], [1, 0], 0.0, batch=1)
        self.assertAlmostEqual(f["forecast"], 2.0)
        self.assertAlmostEqual(f["margin"], 1.0, places=6)
        self.assertEqual(f["new"], [0, 1])
        hard = price(g, [], [0, 1])[0]
        self.assertEqual(hard["objective"], 2.0)

    def test_only_joint_activations(self):
        g = toy()
        a = np.array([0])
        p = np.array([1, 2])
        before, x, _ = price(g, a, [])
        costs, _ = singles(g, a, p, before["objective"], x)
        np.testing.assert_array_equal(costs, [9.0, 9.0])
        with redirect_stdout(StringIO()):
            history = closure(g, a, p, 10.0)
        self.assertEqual(len(history), 1)
        self.assertEqual(history[0]["mode"], "interaction")
        self.assertAlmostEqual(history[0]["after"], 10.0)

    def test_deletion(self):
        g = toy()
        active = np.array([0])
        extra = np.array([1, 2])
        result, _, _ = shrink(g, active, np.array([1, 2, 3]), np.array([3, 1, 2]), 9)
        self.assertEqual(result["selected"], [1, 2])
        y = np.array([[0, 2 * UNIT], [UNIT, UNIT]], np.int64)
        self.assertEqual(check(g, active, extra, y, 9).tolist(), [9 * UNIT, 9 * UNIT])
        y[1, 0] += 1
        with self.assertRaises(ValueError):
            check(g, active, extra, y, 9)

    def test_occurrence_repair(self):
        g = Game(
            Bank(
                1,
                0,
                csr_matrix([[1, -1, -1], [0, 3, 0], [0, 0, 3]]),
                np.array([0, 1, 1]),
                {},
            )
        )
        y = lift(g, np.array([0, 1, 2]), np.array([2 / 3, 1 / 3, 1 / 3]))
        self.assertEqual(y[0], y[1] + y[2])
        self.assertEqual(y[0], 66666668)

    def test_invalid_activation_or_price(self):
        g = toy()
        with self.assertRaises(ValueError):
            price(g, [0], [0])
        with self.assertRaises(ValueError):
            price(g, [0], [1, 1])
        with self.assertRaises(ValueError):
            validate(
                g, np.array([0]), np.array([1]), None, np.ones(2), np.ones(4), 0.0, 0.0
            )

    def test_flooring_primitive_prices(self):
        a, b, terms = rounded(
            csr_matrix([[1, 1], [1, 0]]),
            np.array([3, 1]),
            np.array([0, 1]),
            np.array([0.5, 0.5]),
        )
        self.assertEqual(terms, [(0, D // 2), (1, D // 2)])
        np.testing.assert_equal(a, [1, 1])
        self.assertEqual(b, 2)
