"""Regression tests for the hard-budget opening experiment."""

import unittest
from pathlib import Path

from stitches_rights import CAP, MINIMUM, SCAN, budget, command, fee
from stitches_rights_cuts import cut
from stitches_rights_report import bucket, compare
from stitches_rights_run import proposal


class OpeningTests(unittest.TestCase):
    def test_rounding(self):
        self.assertEqual(list(map(fee, [0, 1, 80, 81])), [0, 1, 1, 2])

    def test_guard(self):
        self.assertEqual(budget(CAP - MINIMUM), MINIMUM)
        self.assertEqual(budget(CAP - MINIMUM + 1), 0)

    def test_founder(self):
        args = command(Path("i"), Path("o"), "source", None, 0, MINIMUM, ["partner"])
        self.assertEqual(args[args.index("--donor") + 1], "partner")
        self.assertNotIn("--grammar-snapshot", args)

    def test_both_cursors(self):
        args = command(
            Path("i"),
            Path("o"),
            "source",
            "checkpoint",
            4,
            MINIMUM,
            ["donor"],
            ["A", "B"],
        )
        self.assertEqual(args[args.index("--donor") + 1], "donor")
        self.assertEqual(
            [args[i + 1] for i, v in enumerate(args) if v == "--cursor"], ["A", "B"]
        )
        self.assertEqual(args[args.index("--cursor-policy") + 1], "race")

    def test_construct(self):
        args = command(Path("i"), Path("o"), "source", "s", 4, MINIMUM, integrated=True)
        self.assertEqual(args[args.index("--construct") + 1], "tbr")
        self.assertEqual(args[args.index("--construct-work") + 1], SCAN)
        self.assertEqual(args[args.index("--tbr-positions") + 1], 32)
        self.assertNotIn("--tbr-reuse", args)

    def test_tied_prices(self):
        start = {"group": "base", "case": "x", "work": 17, "generator": 5, "pilot": 3}
        label = {"work": 11, "charge": 2, "price": 8, "checkpoint": "r"}
        tbr = {"work": 21, "charge": 5, "price": 8, "checkpoint": "p"}
        scan = {"best": 8, "start": 9, "path": "donor", "work": 5}

        def choose(mode):
            return proposal(mode, start, label, tbr, scan, {**scan, "work": 9}, CAP)

        self.assertEqual(choose("pick")["snapshot"], "p")
        self.assertEqual(choose("pick")["spent"], 64)
        self.assertEqual(choose("race")["cursor"], "tl")
        self.assertEqual(choose("serial")["spent"], 47)
        self.assertEqual(choose("native_serial")["spent"], 38)

    def test_gain(self):
        self.assertEqual(
            list(map(bucket, [0, 1, 4, 5, 9, 10])),
            ["0", "1-4", "1-4", "5-9", "5-9", "10+"],
        )

    def test_reversal(self):
        a = {
            "admission": 9,
            "job2": 9,
            "job4": 8,
            "job6": 8,
            "job8": 8,
            "floor": 5,
            "total": 10,
        }
        b = {**a, "admission": 10, "job8": 7, "total": 11}
        self.assertEqual(compare(a, b)["reversed"], 1)
        self.assertEqual(compare(b, a)["comeback"], 1)
        self.assertEqual(compare(a, b)["saved_work"], 1)

    def test_commit_boundary(self):
        rows = [(10, 5, 1, 0), (12_000_000, 4, 1, 2), (12_000_001, 4, 2, 2)]
        self.assertEqual(cut(rows, 12)["floor"], 1)
        self.assertEqual(cut(rows, 12)["jobs"], 2)
        self.assertEqual(cut(rows, 12)["full"], 0)
        self.assertEqual(cut(rows, 13)["floor"], 2)


if __name__ == "__main__":
    unittest.main()
