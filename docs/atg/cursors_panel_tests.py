"""Small independent checks on the live hard-cap policies."""

import unittest
from unittest.mock import patch

from cursors_panel_live import guard, remaining, route
from cursors_panel_native import MINIMUM, allowances
from cursors_panel_owners import exposure
from cursors_panel_plan import FINAL, LIVE_CAP, METHODS
from response_schedule_lock import tariff


class Portfolio(unittest.TestCase):
    def test_guard_at_minimum_and_exact_fit(self):
        self.assertTrue(guard(MINIMUM, 2))
        self.assertFalse(guard(MINIMUM - 1, 2))
        self.assertTrue(guard(20_000_000, 20_000_000))
        self.assertFalse(guard(20_000_000 - 1, 20_000_000))

    def test_tariff_and_escrow(self):
        self.assertEqual([tariff(x) for x in (0, 1, 79, 80, 81)], [0, 1, 1, 1, 2])
        rows = [{"work": LIVE_CAP - 10 - MINIMUM - FINAL}, {"work": 5}]
        self.assertTrue(guard(remaining(rows, 5, FINAL), 1))
        self.assertFalse(guard(remaining(rows, 6, FINAL), 1))

    def test_proof_allowance(self):
        self.assertEqual(
            allowances(LIVE_CAP, "initial", False), (3_000_000, 59_000_000, 60_000_000)
        )
        for amount in (
            MINIMUM,
            MINIMUM + 1,
            60_000_003,
            120_000_000,
            126_000_000,
            LIVE_CAP,
        ):
            p, first, total = allowances(amount, "step0", False)
            self.assertEqual(total - first, 1_000_000)
            self.assertLessEqual(p + total, amount // 2)
        with self.assertRaises(ValueError):
            allowances(MINIMUM - 1, "step2", False)

    def test_deferral_budget(self):
        self.assertEqual(allowances(MINIMUM, "step2", True), (1, 1, 1))
        self.assertEqual(
            allowances(FINAL, "terminal", False), (128000, 1000000, 1000000)
        )
        with self.assertRaises(ValueError):
            allowances(FINAL - 1, "terminal", False)

    @patch("cursors_panel_live.estimate", return_value={})
    def test_trigger_and_lexical_price_order(self, _):
        init = {"unresolved": 1, "receipt": "A"}
        starts = [
            {"arm": a, "score": cost, "receipt": a, "complete": 1}
            for a, cost in (("shared", 95), ("compensation", 95), ("none", 94))
        ]
        result = route(None, "founder", [init, *starts], None, None, 5)
        self.assertEqual(
            result["choices"], {m: ["none", "compensation", "shared"] for m in METHODS}
        )
        self.assertEqual(result["quotes"]["shared"]["deadline_tail"], 20_000_000)
        init["unresolved"] = 0
        result = route(None, "founder", [init, *starts[:2]], None, None, 5)
        self.assertEqual(result["choices"]["single"], ["shared"])
        self.assertEqual(result["choices"]["linear"], [])

    def test_dropped_receipt_can_keep_both_endpoints(self):
        rows = [
            {"arm": a, "score": score, "lower": lb}
            for a, score, lb in (
                ("initial", 112, 54),
                ("first", 92, 65),
                ("dropped", 90, 66),
                ("last", 90, 55),
            )
        ]
        best, proof, cost, lower = exposure(rows, ["first"])
        self.assertIs(best, rows[2])
        self.assertIs(proof, rows[2])
        self.assertEqual((cost, lower), (92, 65))
        rows[1]["lower"] = 70
        self.assertIs(exposure(rows, ["first"])[1], rows[1])


if __name__ == "__main__":
    unittest.main()
