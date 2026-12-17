"""Fixed small examples for publication rights, order and matched opportunity."""

import unittest

from bundles_panel_grade import bought, order
from bundles_panel_starts import ARMS


class Tests(unittest.TestCase):
    def test_schedule(self):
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
        static = order(("none",), ("none",), True)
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
