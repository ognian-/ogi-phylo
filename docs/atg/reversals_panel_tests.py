"""Small causal no-lookahead and ownership tests without running any fresh experiments."""

import unittest
from pathlib import Path
from unittest.mock import patch

import numpy as np

from reversals_panel_audit import shared
from reversals_panel_grade import endpoint, frontier, interval, targets
from reversals_panel_horizons import reversal
from reversals_panel_live import LONG, SHORT, argv
from reversals_panel_start import inputs
from reversals_panel_switch import account


class Founders(unittest.TestCase):
    def test_independent_shapes(self):
        for i in range(16):
            c = f"test-{i:03}"
            x = inputs(c)
            y = inputs(c, True)
            self.assertEqual(y["reference"], x["reference"] + "ACGT")
            leaves = sorted(x["leaves"])
            columns = []
            for j in range(1, 5):
                column = [y["leaves"][k][-j] for k in leaves]
                self.assertEqual(set(column), set("ACGT"))
                columns.append(tuple(column.index(v) for v in column))
            self.assertEqual(len(set(columns)), 4)
            self.assertEqual({k: v[:-4] for k, v in y["leaves"].items()}, x["leaves"])

    def test_control(self):
        row = {
            "cursor": "lt",
            "cursor0": "p0",
            "cursor1": "p1",
            "donor": "p",
            "source": "s",
            "snapshot": "u",
            "rounds": "4",
            "remaining": "49000000",
            "policy": "0110",
        }
        cmd = argv(Path("native"), Path("trial"), row)
        self.assertNotIn("--cursor-policy", cmd)
        self.assertEqual(cmd[cmd.index("--cursor-plan") + 1], "0110")
        self.assertEqual(cmd.count("--cursor"), 2)
        self.assertEqual(cmd[cmd.index("--online-work") + 1], 49_000_000)
        outside = argv(
            Path("native"),
            Path("trial"),
            {**row, "cursor": "", "donor": "", "rounds": "16", "policy": "tbr32"},
        )
        self.assertNotIn("--cursor-plan", outside)
        self.assertNotIn("--donor", outside)

    def test_matching(self):
        for h in (SHORT, LONG):
            self.assertTrue(all(k.startswith("01") for k in h[:4]))
            for a, b in zip(h[:2], h[2:4], strict=True):
                n = 2 + (len(a) - 2) // 2
                self.assertEqual(a[:n], b[:n])
                self.assertNotEqual(a[n], b[n])
            self.assertLessEqual(int(h[-1][3:]), 32)
        a = {"policy": "0100", "binding": "abc", "used": 123}
        b = {**a, "policy": "0101"}
        self.assertTrue(shared(a, b))
        self.assertFalse(shared(a, {**b, "used": 124}))
        self.assertFalse(shared(a, {**b, "binding": "def"}))


class Comparisons(unittest.TestCase):
    def test_strict_reversal(self):
        flip = reversal([80, 81], [77, 72])
        self.assertEqual((flip["strict_reversal"], flip["lost"]), (1, 5))
        tied = reversal([80, 80], [77, 72])
        self.assertEqual(
            (tied["strict_reversal"], tied["lost"], tied["tied"]), (0, 5, 1)
        )

    def test_voting(self):
        prices = dict(zip(SHORT, [333, 309, 312, 300, 297], strict=True))
        before = targets(SHORT, prices, 302, 302)
        self.assertEqual((before["price"], before["price_turn"]), ("0100", "0101"))
        self.assertEqual(before["oracle_commit"], "0111")
        self.assertEqual(before["oracle_dual"], "0110")
        self.assertEqual(before["oracle_portfolio"], "tbr24")
        self.assertEqual(before["oracle_after_price"], "0101")
        self.assertEqual(
            targets(SHORT, {k: 1 for k in SHORT}, 302, 302)["price"], before["price"]
        )

    def test_coverage(self):
        changes = [5, 1, -1, 0]
        quality = interval(changes, np.asarray([[0, 1, 2, 3]]))
        self.assertEqual(
            (quality["gross"], quality["harm"], quality["saved"]), (6, 1, 5)
        )
        self.assertEqual(quality["wins"] + quality["losses"] + quality["ties"], 4)

    def test_unknown_proof(self):
        plan = {"current": 420, "challenger": 416, "spent": 21}
        r = {
            "folder": "none",
            "spent": "21",
            "price": "412",
            "floor": "201",
            "total": 4_000_051,
        }
        info = {"start_floor": 197, "tbr_floor": 201}
        events = [
            {"event": "commit", "online_used": 20, "total": 412},
            {
                "event": "proof",
                "verified": False,
                "work": 8,
                "verify_work": 2,
                "guide_work": 0,
            },
        ]
        with patch("reversals_panel_grade.ledger", return_value=events):
            trail = frontier(plan, r, info)
            self.assertEqual(endpoint(trail, 4_000_040), (4_000_021, 416, 201))
            self.assertEqual(endpoint(trail, 4_000_041), (4_000_041, 412, 201))
            self.assertEqual(endpoint(trail, 4_000_051), (4_000_051, 412, 201))
            with self.assertRaises(ValueError):
                frontier(plan, {**r, "total": 4_000_050}, info)

    def test_preserve_prior(self):
        self.assertEqual(
            account(200, [202, 204], 197, [{"TOTAL": 201}]),
            {"local": 200, "offer": 200, "chart": 3, "beyond": 3},
        )
        self.assertEqual(account(200, [198, 205], 197, [{"TOTAL": 198}])["chart"], 1)
        with self.assertRaises(ValueError):
            account(200, [192, 201], 197, [])


if __name__ == "__main__":
    unittest.main()
