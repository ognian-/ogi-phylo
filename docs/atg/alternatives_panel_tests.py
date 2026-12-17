"""Small tests of the exact native, tariff, proof and whole-call clocks."""

import unittest
from unittest.mock import patch

from alternatives_panel_pay import settle
from alternatives_panel_trigger import unresolved


def invocation(name, marks, drop=False):
    return {
        "arm": name,
        "segment": "step0",
        "discarded": drop,
        "charges": {"proof_work": 2, "verify_work": 3},
        "checkpoints": [
            {
                "native": at,
                "planned": at + 5,
                "jobs": jobs,
                "price": score,
                "witness": name,
                "lower": lower,
                "proof": name if lower else "",
            }
            for at, jobs, score, lower in marks
        ],
    }


class Portfolio(unittest.TestCase):
    def setUp(self):
        self.calls = [
            invocation("first", [(10, 0, 100, 60)]),
            invocation("tree", [(16, 0, 97, 0), (20, 2, 94, 58)]),
            invocation("certificate", [(25, 2, 98, 70), (30, 4, 91, 68)], True),
            invocation("late", [(38, 6, 82, 72)]),
        ]

    def test_incomplete_call_counts_until_barrier(self):
        r = settle(self.calls, 100, 26)
        self.assertEqual(
            (r["used"], r["calls"], r["overrun"], r["launched"]), (30, 3, 4, 4)
        )
        self.assertEqual(
            (r["paid"], r["jobs"], r["score"], r["lower"]), (25, 2, 94, 70)
        )
        self.assertEqual((r["witness"], r["proof"]), ("tree", "certificate"))
        self.assertEqual((r["retained"], r["dropped"], r["dropped_proof"]), (60, 10, 5))

    def test_hard_cut_and_tariff(self):
        r = settle(self.calls, 100, 26, hard=True)
        self.assertEqual(
            (r["used"], r["jobs"], r["overrun"], r["lower"]), (20, 2, 0, 60)
        )
        r = settle(self.calls, 100, 26, clock="planned")
        self.assertEqual((r["used"], r["jobs"], r["lower"]), (35, 2, 60))

    def test_ties_and_exact_cut(self):
        r = settle(self.calls, 100, 30)
        self.assertEqual(
            (r["calls"], r["used"], r["score"], r["lower"]), (3, 30, 91, 70)
        )
        self.assertEqual((r["kept"], r["retained"]), (94, 60))

    def test_unfunded_bootstrap(self):
        r = settle(self.calls, 100, 9)
        self.assertEqual(
            (r["score"], r["witness"], r["lower"], r["used"]), (100, "source", "", 10)
        )
        self.assertEqual(settle(self.calls, 100, 9, hard=True)["calls"], 0)

    @patch("alternatives_panel_trigger.ledger")
    def test_counter_can_stop_below_limit(self, events):
        events.return_value = [
            {
                "event": "proof",
                "stop": "verification_unresolved",
                "verify_work": 58_999_941,
            }
        ]
        self.assertTrue(unresolved({"snapshot": "snapshot", "floor": ""}))
        self.assertFalse(unresolved({"snapshot": "snapshot", "floor": "185"}))
        events.return_value = [{"event": "proof", "stop": "production_incomplete"}]
        self.assertFalse(unresolved({"snapshot": "snapshot", "floor": ""}))


if __name__ == "__main__":
    unittest.main()
