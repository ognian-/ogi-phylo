"""Small checks for retention accounting, order and outcome semantics."""

import unittest
from pathlib import Path

from futures_rights import CAP, FORECAST, RESERVE, cost, predecessor
from futures_rights_grade import quote_tariff
from futures_rights_report import band, contrast, cut
from futures_rights_retry import fields, grant
from futures_rights_retry_gate import keep
from futures_rights_run import argv, proposal, update_order
from stitches_rights import FINAL


def inputs():
    start = {
        "case": "x",
        "group": "base",
        "work": 17,
        "generator": 5,
        "pilot": 0,
        "price": 12,
        "source": "s",
        "checkpoint": "start",
    }
    label = {"work": 11, "charge": 2, "price": 9, "checkpoint": "r", "witness": "rw"}
    current = {"work": 21, "charge": 5, "price": 8, "checkpoint": "p", "witness": "pw"}
    scan = {"best": 8, "start": 12, "path": "donor"}
    return start, current, label, scan


def event(cursor, before, after):
    return {
        "event": "search",
        "cursor": cursor,
        "cursor_before": before,
        "cursor_after": after,
    }


class FutureTests(unittest.TestCase):
    def test_predecessor(self):
        args = predecessor(Path("pre"), Path("target"), inputs()[0], ["partner"])
        self.assertIn("partner", args)
        self.assertNotIn("--proof-work", args)
        self.assertEqual(args[-2:], ["--final-proofs", FINAL])

    def test_same_grant(self):
        for mode in ("tbr8", "tbr10", "tbr12", "race", "both"):
            arm = proposal(mode, *inputs())
            self.assertEqual(arm["spent"] + arm["remaining"] + RESERVE, CAP)
            self.assertEqual(arm["spent"], 61 if mode in ("race", "both") else 48)

    def test_no_demand(self):
        cheap = proposal("tbr12", *inputs())
        self.assertEqual(cheap["challenger"], "")
        self.assertEqual(cheap["cursor0"], "")
        args = argv(Path("f"), Path("target"), cheap)
        self.assertNotIn("--donor", args)
        self.assertNotIn("--cursor", args)
        self.assertEqual(args[args.index("--rounds") + 1], 6)

    def test_mixed(self):
        race = proposal("race", *inputs())
        args = argv(Path("f"), Path("target"), race)
        self.assertEqual(
            [args[i + 1] for i, v in enumerate(args) if v == "--cursor"], ["pw", "rw"]
        )
        self.assertEqual(args[args.index("--cursor-policy") + 1], "race")
        self.assertEqual(args[args.index("--donor") + 1], "donor")

    def test_first_tie(self):
        start, current, label, scan = inputs()
        label["price"] = 8
        self.assertEqual(proposal("race", start, current, label, scan)["cursor"], "tl")
        label["price"] = 7
        self.assertEqual(proposal("race", start, current, label, scan)["cursor"], "lt")

    def test_reversal(self):
        race = proposal("race", *inputs())
        seq = [event(0, 8, 7), event(1, 9, 5), event(1, 5, 4), event(1, 4, 4)]
        self.assertEqual(update_order(race, seq), "tlll")
        seq[2] = event(0, 7, 5)
        with self.assertRaises(ValueError):
            update_order(race, seq)

    def test_probe_tie(self):
        seq = [event(0, 8, 7), event(1, 9, 7), event(0, 7, 7)]
        self.assertEqual(update_order(proposal("race", *inputs()), seq), "tlt")

    def test_tariff(self):
        amount = cost({"parse_inside_outside_ns": 77, "beam_ns": 3, "assembly_ns": 1})
        self.assertEqual(amount, 2)
        self.assertEqual(quote_tariff("early", 0, amount), FORECAST)
        self.assertEqual(quote_tariff("menu", 0, amount), FORECAST + 2)
        self.assertEqual(quote_tariff("menu", 1, amount), FORECAST)
        with self.assertRaises(ValueError):
            quote_tariff("menu", 0, RESERVE)

    def test_work_frontier(self):
        points = [(4, 11, 7, 0), (10, 8, 7, 2), (11, 8, 8, 2)]
        self.assertEqual(cut(points, 10)["floor"], 7)
        self.assertEqual(cut(points, 11)["floor"], 8)
        self.assertEqual(cut(points, 11)["completed"], 1)

    def test_verifier_status_line(self):
        raw = "load S\nload W\ntopology_verify S status=unresolved work=999964"
        self.assertEqual(fields(raw, "topology_verify")["status"], "unresolved")
        self.assertEqual(grant(40_000_000, 1000), 7_000_000)
        self.assertEqual(grant(48_000_000, 2000), 3_998_000)

    def test_same_owner_retry(self):
        self.assertTrue(keep({"phase": "small"}, False))
        self.assertTrue(keep({"phase": "large"}, True))
        self.assertFalse(keep({"phase": "large"}, False))

    def test_gap(self):
        r = dict.fromkeys(
            ["admission", "job2", "job4", "job6", "job8", "job10", "job12"], 15
        )
        a = {**r, "price": 10, "floor": 6, "total": 42}
        b = {**r, "price": 12, "floor": 7, "total": 46}
        d = contrast(a, b)
        self.assertEqual(d["joint_gain"], 1)
        self.assertEqual(d["pareto"], 0)
        self.assertEqual(d["saved_work"], 4)
        self.assertEqual(band(0), "not_displaced")
        self.assertEqual(band(4), "1-4")
        self.assertEqual(band(9), "5-9")
        self.assertEqual(band(11), "10+")


if __name__ == "__main__":
    unittest.main()
