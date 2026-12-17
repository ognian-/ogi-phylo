"""Small deterministic ownership, trigger, four-state and tariff boundaries."""

import unittest

from foundry_policy import assign, ft
from futures_panel_plan import BOOT, CAP, data
from futures_panel_rank import Extended
from futures_panel_report import cumulative
from futures_panel_run import affordable, current, partner, trial, winner
from repairs_panel_tests import call
from stitches_panel_plan import SHORT


def item(*args, **kwargs):
    x = call(*args, **kwargs)
    return {
        **x,
        "case": "fixture",
        "literal": x["folder"] + str(x["score"]),
        "commit": x["folder"] + "_" + str(x["score"]),
    }


class TestBuyer:
    def __init__(self):
        self.last = []
        self.purchases = []

    def buy(self, arm, step, owner, limit, purse):
        self.purchases.append((step, arm, limit, purse))
        decrement = 10 if step == "tail4" and arm == "none" else 1
        return item(
            arm, step, limit, 100, owner["score"] - decrement, skip=purse == (1, 1, 1)
        )

    def terminal(self, owner, program):
        self.last.append((owner["arm"], program))
        cap = 5_000_000 if program == SHORT else 8_000_000
        return item(
            owner["arm"],
            "terminal",
            cap,
            50,
            owner["score"],
            80 if owner["arm"] == "shared" else 75,
        )


def play(method, room=80_000_000, trigger=False, safe=True):
    buyer = TestBuyer()
    cash = CAP - 1
    first = item("initial", "initial", BOOT, 3_000_000, 100, 0 if trigger else 77)
    first["unresolved"] = int(trigger)
    reserve = 5_000_000 * trigger
    cash -= reserve + first["work"]
    arms = ["shared", "compensation", "none"]
    starts = []
    for i, a in enumerate(arms):
        work = (cash - room) // (len(arms) - i)
        starts.append(item(a, "step0", cash, work, 90 + i))
        cash -= work
    opened = {
        "initial": first,
        "records": starts,
        "reserve": reserve,
        "stop": "",
        "fee": 1,
    }
    choices = {
        k: {"continuation": ",".join(arms if k == "triple" or trigger else arms[:2])}
        for k in ("guarded", "double", "triple")
    }
    outcome = trial(
        buyer, opened, choices, {"median": int(safe), "high_tail": 20_000_000}, method
    )
    return buyer, {r["rule"]: r for u, r in outcome}


class Scheduling(unittest.TestCase):
    def test_exact_reserve(self):
        self.assertTrue(affordable(36_000_000, 20_000_000))
        self.assertFalse(affordable(35_999_999, 20_000_000))
        for left, expected in [(36_000_499, 0), (36_000_500, 1)]:
            _, out = play("delay", left)
            self.assertEqual(out["winner"]["extra"], expected)

    def test_matched_fork(self):
        a, b = play("delay")
        x, y = play("extend")
        self.assertEqual(a.purchases[:-1], x.purchases[:-1])
        self.assertEqual(b["winner"]["fork_room"], y["winner"]["fork_room"])
        self.assertEqual(b["winner"]["owner"], "none")
        self.assertEqual(y["winner"]["owner"], "shared")
        self.assertEqual(b["winner"]["score"], 81)
        self.assertEqual(b["prior"]["lower"], 80)
        self.assertEqual(b["both"]["lower"], 80)
        self.assertEqual(b["both"]["terminal"], 2)
        self.assertEqual(b["winner"]["lower"], 77)
        self.assertEqual(b["winner"]["witness"], b["prior"]["witness"])

    def test_unresolved(self):
        a, b = play("delay", trigger=True)
        self.assertEqual([x[-1] for x in a.last], [SHORT] * 4)
        self.assertEqual(b["winner"]["extra"], 0)
        self.assertEqual(b["winner"]["lower"], 75)
        self.assertEqual(b["prior"]["used"], b["winner"]["used"])

    def test_blocked(self):
        a, b = play("delay", safe=False)
        x, y = play("double")
        self.assertEqual(a.purchases, x.purchases)
        self.assertEqual(b["winner"]["used"], y["winner"]["used"])
        self.assertEqual(b["both"]["terminal"], 1)

    def test_owner_identity(self):
        r = [
            item(a, s, 500, 40, x)
            for a, s, x in [
                ("a", "step0", 201),
                ("b", "step0", 202),
                ("a", "step2", 200),
                ("b", "step2", 201),
                ("a", "tail4", 200),
                ("b", "tail4", 200),
            ]
        ]
        self.assertIs(winner(r), r[2])
        self.assertIs(current(r), r[4])
        self.assertIs(partner(r, r[4], ["a", "b"]), r[3])
        self.assertIs(partner(r, r[2], ["a", "b"]), r[1])

    def test_matched_publication(self):
        u = [
            {"folder": str(i), "before": i * 10, "after": (i + 1) * 10}
            for i in range(2)
        ]
        marks = {
            "0": [{"score": 101, "lower": 82, "spent": 10}],
            "1": [
                {"score": 99, "lower": 0, "spent": 4},
                {"score": 99, "lower": 87, "spent": 10},
            ],
        }
        self.assertEqual(cumulative(u, marks, 14, True), (99, 82))
        self.assertEqual(cumulative(u, marks, 14, False), (101, 82))
        self.assertEqual(cumulative(u, marks, 20, False), (99, 87))

    def test_four(self):
        c = "test-000"
        full = data(c, True)
        costs = Extended(c)
        for k in range(1, 5):
            self.assertEqual({s[-k] for s in full["leaves"].values()}, set("ACGT"))
        for a, b in [(0, 0), (0, 41), (0, 255)]:
            t = ft.tree(full, a, b)
            self.assertEqual(costs.price(t), assign(full, t)[1])


if __name__ == "__main__":
    unittest.main()
