"""Fixed small examples for publication rights, order and matched opportunity."""

import unittest
from unittest.mock import patch

from preserve_panel_grade import bought, order, score
from preserve_panel_owners import inspect
from preserve_panel_starts import ARMS, OLD_ORDER


class Tests(unittest.TestCase):
    @patch("preserve_panel_grade.read", return_value={"evidence": []})
    def test_adaptive_payment(self, _):
        spec = {
            "case": "f",
            "admission": 100,
            "work": 2_000_000,
            "check_cpu": 0,
            "solve_cpu": 0,
            "snapshot": "/initial/run/grammar-000000",
            "floor": "",
            "alignment": "a",
            "reference": "r",
        }
        lookup = {}
        for arm, segment, price, lower in (
            ("shared", "step0", 91, 51),
            ("compensation", "step0", 92, 54),
            ("none", "step0", 94, 57),
            ("shared", "step2", 87, 52),
            ("shared", "tail4", 83, 54),
        ):
            n = 4 if segment == "tail4" else 2
            call = {
                "work": 20_000_000,
                "check_cpu": 0,
                "solve_cpu": 0,
                "producer_work": 8,
                "proof_work": 7,
                "verify_work": 6,
                "folder": f"/f/{arm}/{segment}",
            }
            events = [
                {
                    "work": 20_000_000 * j // n,
                    "price": price,
                    "lower": lower,
                    "jobs": j,
                    "snapshot": "search",
                    "evidence": "proof",
                    "reason": "search",
                }
                for j in range(2, n + 1, 2)
            ]
            lookup["f", arm, segment] = call, events
        result = score(
            spec, lookup, 0, 1_000_000_000, "residual", ARMS[:3], ("shared",)
        )
        self.assertEqual(
            (result["jobs"], result["score"], result["lower"]), (12, 83, 57)
        )
        self.assertEqual(
            (result["discarded"], result["discarded_proof"]), (40_000_000, 26)
        )
        self.assertEqual((result["score64_jobs"], result["planned64_jobs"]), (6, 4))
        self.assertEqual((result["score64_lower"], result["planned64_lower"]), (57, 54))
        with patch("preserve_panel_owners.credential", return_value=(57, "seal")):
            row = inspect(
                result,
                spec,
                64_000_000,
                {k: v[1] for k, v in lookup.items()},
                "64",
                57,
                91,
                result["proof64"],
            )
        self.assertEqual((row["jobs"], row["opened"], row["gain"]), (6, 3, 6))
        self.assertEqual((row["lower"], row["retained_lower"]), (57, 51))

    def test_schedule(self):
        self.assertEqual(ARMS, ("shared", "compensation", "none", "natural"))
        self.assertEqual(OLD_ORDER, ("none", "compensation", "natural", "shared"))

        plan = order(ARMS, ("shared", "natural"))
        self.assertEqual(plan[:4], [("step0", a) for a in ARMS])
        self.assertEqual(
            plan[4:],
            [
                ("step2", "shared"),
                ("step2", "natural"),
                ("tail4", "shared"),
                ("tail4", "natural"),
            ],
        )
        self.assertEqual(sum(2 if s.startswith("step") else 4 for s, _ in plan), 20)
        static = order(("shared",), ("shared",), True)
        self.assertEqual(sum(2 if s.startswith("step") else 4 for s, _ in static), 20)

    def test_ownership(self):
        def event(work, price, lower, name):
            return {
                "native": work,
                "planned": work + 5,
                "jobs": work // 10,
                "price": price,
                "lower": lower,
                "witness": name,
                "evidence": name,
            }

        records = [
            event(10, 95, 40, "old"),
            event(20, 88, 0, "best"),
            event(30, 93, 61, "discarded"),
        ]
        a = bought("native", 100, records, 30)
        self.assertEqual(
            (a["score"], a["lower"], a["witness"], a["proof"]),
            (88, 61, "best", "discarded"),
        )
        self.assertEqual(a["jobs"], 3)
        self.assertEqual(bought("planned", 100, records, 30)["lower"], 40)
        self.assertEqual(bought("native", 100, records, 19)["score"], 95)
        self.assertEqual(bought("native", 100, records, 9)["lower"], "")
        self.assertEqual(bought("native", 100, records, 9)["score"], 100)

    def test_tied_ownership(self):
        records = [
            {
                "native": 10 * i,
                "price": 91,
                "lower": 49,
                "jobs": 2 * i,
                "witness": str(i),
                "evidence": str(i),
            }
            for i in (1, 2)
        ]
        a = bought("native", 100, records, 20)
        self.assertEqual(
            (a["witness"], a["proof"], a["paid"], a["jobs"]), ("1", "1", 20, 4)
        )


if __name__ == "__main__":
    unittest.main()
