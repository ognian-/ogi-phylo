"""Small deterministic tests for lock, restart and ownership semantics."""

import unittest

from construct_policy_grade import contrast, interval, join
from construct_policy_proof import costs
from construct_policy_select import choose


class PolicyTest(unittest.TestCase):
    def test_select_uses_spread_then_price_then_name(self):
        rows = [
            {"candidate_id": str(i), "binary": ok, "spread": spread, "four": p}
            for i, (ok, spread, p) in enumerate(
                [(0, 100, 1), (1, 3, 10), (1, 4, 12), (1, 4, 11), (1, 4, 11)]
            )
        ]
        self.assertIsNone(choose(rows[:1]))
        self.assertIs(choose(reversed(rows)), rows[3])

    def test_paired_contrast(self):
        self.assertEqual(
            contrast([-1, 0, 1, 4]), {"n": 4, "sum": 4, "win": 2, "tie": 1, "loss": 1}
        )
        self.assertEqual(interval([2] * 64), {"mean": 2, "lo": 2, "hi": 2})
        self.assertEqual(interval([0, 2]), interval([0, 2]))

    def test_receipt_ownership(self):
        receipts = [
            {"lower": "90", "upper": "102", "owner_path": "old"},
            {"lower": "88", "upper": "98", "owner_path": "new"},
            {"lower": "", "upper": "", "owner_path": "unresolved"},
        ]
        self.assertIsNone(join(receipts[2:]))
        self.assertEqual(
            join(receipts),
            {
                "lower": 90,
                "upper": 98,
                "gap": 8,
                "lower_owner": "old",
                "upper_owner": "new",
            },
        )

    def test_crossed_and_deduplicated_pairs(self):
        rows = [
            {
                "case": "same",
                "method": m,
                "source_sha": s,
                "witness_sha": w,
                "arrival": p,
            }
            for m, s, w, p in [
                ("ordered", "a", "b", 10),
                ("lookahead", "a", "b", 10),
                ("wide", "c", "d", 8),
            ]
        ]
        groups = list(costs(rows))
        self.assertEqual(len(groups), 10)
        owners = [
            (a["method"], b["method"])
            for _, cap, _, pairs in groups
            if cap == 12
            for a, b in pairs
        ]
        self.assertCountEqual(
            owners,
            [
                ("ordered", "ordered"),
                ("lookahead", "lookahead"),
                ("wide", "wide"),
                ("ordered", "wide"),
                ("wide", "ordered"),
            ],
        )
        rows[-1]["arrival"] = 10
        self.assertEqual(len(list(costs(rows))), 8)


if __name__ == "__main__":
    unittest.main()
