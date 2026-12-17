"""Small deterministic tests for admission, retries, proof ownership and billing."""

import unittest

from turns_panel_ladder import EXTRA
from turns_panel_plan import BOOT, CAP, LADDER
from turns_panel_stream import policy, scope


def call(arm, step, limit, cost, price, lower=0, skip=False):
    key = arm + "/" + step
    return {
        "arm": arm,
        "step": step,
        "folder": key,
        "score": price,
        "lower": lower,
        "proof": key if lower else "",
        "witness": key,
        "work": cost,
        "limit": limit,
        "deferred": int(skip),
        "unresolved": 0,
        "complete": 1,
        "jobs": 0 if step in ("initial", "terminal") else 2,
        "proof_work": 0,
        "verify_work": 0,
        "producer_work": 0,
        "coordinate": 0,
        "solve_cpu": 0,
        "check_cpu": 0,
        "attempts": 0,
        "verified": 0,
    }


class Buyer:
    def __init__(self):
        self.purchases = []

    def buy(self, a, step, owner, limit, purse):
        self.purchases.append((a, step, limit, purse))
        if step == "terminal":
            return call(a, step, limit, 50, owner["score"], 70)
        return call(a, step, limit, 100, owner["score"] - 1, skip=purse == (1, 1, 1))


def schedule(mode, trigger=False, proof=80, room=30_000_000):
    buyer = Buyer()
    initial = call("initial", "initial", BOOT, 30_000_000, 100, proof)
    initial["unresolved"] = int(trigger)
    reserve = 5_000_000 * int(trigger)
    hot = ["shared", "compensation", "none"]
    funds = CAP - 1 - initial["work"] - reserve
    starts = []
    for i, a in enumerate(hot):
        cost = (funds - room) // (len(hot) - i)
        starts.append(
            call(a, "step0", funds, cost, 90 + i, 66 if i and proof else 0, trigger)
        )
        funds -= cost
    assert funds == room
    opens = {
        "initial": initial,
        "records": starts,
        "stop": "",
        "fee": 1,
        "reserve": reserve,
    }
    decision = {
        "case": "case",
        "method": "linear",
        "prefix": ",".join(hot),
        "continuation": ",".join(hot) if trigger else "shared",
    }
    expenses = {
        a: {"opening": 1, "deadline_first": 40_000_000, "deadline_tail": 16_000_000}
        for a in hot
    }
    _, r = policy(
        buyer,
        opens,
        decision,
        {"fee": 1, "menu_ns": 80, "fit_ns": 0},
        expenses,
        mode,
        False,
    )
    return r, buyer.purchases


class WorkCaps(unittest.TestCase):
    def test_strict_stop_and_retry(self):
        old, a = schedule("guard")
        self.assertEqual(a, [])
        current, b = schedule("defer")
        self.assertEqual((old["score"], current["score"]), (90, 88))
        self.assertEqual([q[-1] for q in b[:2]], [(1, 1, 1)] * 2)
        self.assertEqual(current["proof"], "initial/initial")
        self.assertEqual(current["witness"], "shared/tail4")
        self.assertTrue(current["terminal"])
        self.assertEqual(current["used"], CAP - 30_000_000 + 250)

    def test_veto_without_proof(self):
        result, actions = schedule("defer", proof=0)
        self.assertEqual((result["stop"], actions), ("guard/shared/step2", []))

    def test_floor_for_search(self):
        result, a = schedule("defer", room=12_000_000)
        self.assertEqual(len(a), 1)
        self.assertEqual(result["stop"], "minimum/shared/tail4")
        self.assertFalse(result["terminal"])
        self.assertEqual(schedule("defer", room=11_999_999)[1], [])

    def test_deferral(self):
        result, a = schedule("defer", trigger=True, proof=0)
        self.assertEqual(len(a), 7)
        self.assertTrue(all(q[-1] == (1, 1, 1) for q in a[:6]))
        self.assertEqual(a[-1][-2:], (5_000_000, (128_000, 1_000_000, 1_000_000)))
        self.assertEqual(result["lower"], 70)
        self.assertEqual(result["used"], CAP - 35_000_000 + 650)

    def test_projected_work(self):
        first = call("shared", "step0", CAP, 28_000_000, 90)
        first.update(proof_work=3_000_000, verify_work=15_000_000)
        for stage, remaining in (("step2", 17_000_000), ("tail4", 7_000_000)):
            p, x, y = scope(CAP, stage, "sized", False, first, 30_000_000)
            self.assertEqual((p, x, y), (3_000_000, remaining, remaining + 1_000_000))
        for quote in (1, CAP):
            p, x, y = scope(12_000_000, "tail4", "sized", True, first, quote)
            self.assertLessEqual(2 * (p + y), 12_000_000)
            self.assertEqual(y - x, 1_000_000)

    def test_crossed_probes_once(self):
        pairs = LADDER + EXTRA
        self.assertEqual(len(pairs), len(set(pairs)))
        self.assertEqual(len(pairs), 9)
        self.assertEqual(set(pairs), {(p, v) for p, _ in LADDER for _, v in LADDER})


if __name__ == "__main__":
    unittest.main()
