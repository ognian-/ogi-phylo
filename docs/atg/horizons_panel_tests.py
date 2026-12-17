"""Small independent checks for paid observations, interventions, cutoffs and proof budgets."""

import unittest
from pathlib import Path
from unittest.mock import patch

from horizons_panel_audit import matches
from horizons_panel_grade import decisions, savings
from horizons_panel_live import argv, orders
from horizons_panel_proof import grant, proof_command
from horizons_panel_recover import retry
from horizons_panel_review import match
from horizons_panel_start import inputs
from horizons_panel_transfer import agreement
from reversals_panel_grade import frontier


class FreshInputs(unittest.TestCase):
    def test_paired_patterns(self):
        for i in range(16):
            c = f"test-{i:03d}"
            x = inputs(c)
            y = inputs(c, True)
            self.assertEqual(inputs(c, True), y)
            self.assertEqual(y["reference"], x["reference"] + "ACGT")
            self.assertEqual({k: v[:-4] for k, v in y["leaves"].items()}, x["leaves"])
            # Distinct site partitions even modulo state renaming.
            columns = []
            for j in range(1, 5):
                column = [v[-j] for v in y["leaves"].values()]
                columns.append(tuple(column.index(x) for x in column))
                self.assertEqual(set(column), set("ACGT"))
                counts = [column.count(x) for x in "ACGT"]
                self.assertLessEqual(max(counts) - min(counts), 1)
            self.assertEqual(len(set(columns)), 4)


class Trials(unittest.TestCase):
    def test_common_prefix(self):
        for long in (False, True):
            labels = orders(long)
            self.assertEqual(len(set(labels)), 8)
            self.assertTrue(all(k.startswith("01") for k in labels[:-1]))
            self.assertEqual(int(labels[-1][3:]), 32 if long else 24)
            for i in (0, 1):
                stop = labels[1 + i]
                self.assertTrue(labels[3 + i].startswith(stop))
                self.assertTrue(labels[5 + i].startswith(stop))
                self.assertNotEqual(labels[3 + i][len(stop)], labels[5 + i][len(stop)])
                self.assertEqual(decisions(labels, 10 + i, 10)["price"], labels[3 + i])
                self.assertEqual(decisions(labels, 10 + i, 10)["review"], stop)

    def test_command(self):
        for long in (False, True):
            for p in orders(long):
                row = {
                    "cursor": "tl" if p.isdigit() else "",
                    "cursor0": "a",
                    "cursor1": "b",
                    "donor": "z" if p.isdigit() else "",
                    "source": "s",
                    "snapshot": "r",
                    "remaining": "45000000",
                    "rounds": str(len(p) if p.isdigit() else int(p[3:]) // 2),
                    "policy": p,
                }
                cmd = argv(Path("app"), Path("trial"), row)
                self.assertEqual(cmd.count("--compact-proofs"), 1)
                self.assertIn("--online-release", cmd)
                self.assertEqual(cmd[cmd.index("--online-work") + 1], 45_000_000)
                self.assertEqual(cmd.count("--cursor"), 2 if p.isdigit() else 0)
                if p.isdigit():
                    self.assertEqual(cmd[cmd.index("--cursor-plan") + 1], p)
                else:
                    self.assertNotIn("--cursor-plan", cmd)
                    self.assertNotIn("--donor", cmd)

    def test_prefix_rejects_bad_commit_or_meter(self):
        p = {
            "used": 45,
            "source": "AB",
            "witness": "xy",
            "binding": "01",
            "policy": "010",
        }
        q = {**p, "policy": "0101"}
        self.assertTrue(matches([p], [q, q]))
        for k in ("used", "source", "witness", "binding"):
            self.assertFalse(matches([p], [{**q, k: "bad"}]))
        with self.assertRaises(ValueError):
            matches([p], [])
        self.assertFalse(agreement([], [], 2))


class Meter(unittest.TestCase):
    def test_checkpoint_only(self):
        # A late proof cannot be imported at the cost of the earlier call.
        short = [(12, 101, 80), (17, 100, 80), (20, 100, 89)]
        long = [(12, 101, 80), (17, 100, 80), (21, 92, 80), (24, 92, 82)]
        self.assertEqual(
            savings(long, short),
            {
                "saved": 8,
                "proof": -7,
                "work": -4,
                "matched": 0,
                "matched_lb": -9,
                "reversed": 1,
            },
        )

    def test_keep_prior_bound(self):
        step = {
            "event": "proof",
            "work": 3,
            "guide_work": 0,
            "verify_work": 2,
            "verified": True,
            "lower_bound": 80,
        }
        events = [
            {"event": "commit", "online_used": 6, "total": 99},
            step,
            {**step, "verified": False, "lower_bound": 95},
        ]
        with patch("reversals_panel_grade.ledger", return_value=events):
            journal = frontier(
                {"current": 100, "challenger": 103, "spent": 1},
                {"folder": "never", "total": 4_000_017, "price": 99, "floor": 85},
                {"start_floor": 83, "tbr_floor": 85},
            )
        self.assertEqual(journal[-1], (4_000_017, 99, 85))

    def test_retry_cap(self):
        with self.assertRaises(ValueError):
            retry(Path("app"), Path("trial"), "witness", 7_999_999)
        cmd = retry(Path("app"), Path("trial"), "witness", 8_000_000)
        self.assertEqual(cmd[cmd.index("--final-proofs") + 1], "3000000/1000000")
        self.assertEqual(cmd[cmd.index("--online-work") + 1], 8_000_000)

    def test_regional_work_change(self):
        r = {
            "group": "g",
            "case": "c",
            "policy": "010",
            "used": 60,
            "round": 3,
            "price": 90,
            "witness": "xyz",
        }
        s = {**r, "policy": "0100", "used": 57}
        event = {
            "kind": "regional",
            "input_TOTAL": 100,
            "generation": 2,
            "regional_seed": 4,
            "offers": 1,
            "selected": 3,
            "stop": "bounded_targets",
            "allowance": 30,
            "work": 20,
        }
        seen = []
        with patch(
            "horizons_panel_review.events",
            side_effect=[[event], [{**event, "work": 17}]],
        ):
            self.assertTrue(match(Path("root"), seen, [r], [s]))
        self.assertEqual(seen[0]["extra"], 3)
        with (
            patch("horizons_panel_review.events", return_value=[event]),
            self.assertRaises(ValueError),
        ):
            match(Path("root"), seen, [r], [s])
        self.assertFalse(match(Path("root"), seen, [r], [{**s, "witness": "other"}]))

    def test_reinvestment(self):
        self.assertEqual(grant(9_999_999), 0)
        with self.assertRaises(ValueError):
            proof_command(Path("app"), Path("trial"), "owner", 9_999_999)
        for room in (10_000_000, 10_000_001, 23_000_000, 59_000_000):
            cmd = proof_command(Path("app"), Path("trial"), "owner", room)
            p, v = map(int, cmd[cmd.index("--final-proofs") + 1].split("/"))
            self.assertLessEqual(2 * (p + v), room)
            self.assertEqual(cmd[cmd.index("--online-work") + 1], room)
            self.assertEqual(cmd[cmd.index("--rounds") + 1], 0)
            self.assertEqual(cmd[cmd.index("--source") + 1], "owner")
            self.assertIn("--compact-proofs", cmd)


if __name__ == "__main__":
    unittest.main()
