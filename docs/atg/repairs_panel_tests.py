"""Small deterministic tests for admission, retries, proof ownership and billing."""

import json
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from frontier_actions import digest
from repairs_panel_control import bind
from repairs_panel_final import purse, steps
from repairs_panel_plan import BOOT, CAP, LONG, SHORT
from repairs_panel_stream import policy
from repairs_panel_stream import schedule as allowances
from turns_panel_stream import scope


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

    def terminal(self, winner, limit):
        return self.buy(winner["arm"], "terminal", winner, limit, purse(SHORT))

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
        self.assertEqual(len(a), 2)
        self.assertEqual(result["stop"], "minimum/shared/tail4")
        self.assertTrue(result["terminal"])
        self.assertEqual(schedule("defer", room=11_999_999)[1], [])

    def test_deferral(self):
        result, a = schedule("defer", trigger=True, proof=0)
        self.assertEqual(len(a), 7)
        self.assertTrue(all(q[-1] == (1, 1, 1) for q in a[:6]))
        self.assertEqual(a[-1][-2:], (5_000_000, (384_000, 1_000_000, 2_000_000)))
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

    def test_modes(self):
        for mode in ("full", "combined", "defer"):
            result, actions = schedule(mode)
            self.assertEqual([x[-1] for x in actions], [(1, 1, 1)] * 2 + [purse(SHORT)])
            self.assertEqual(result["lower"], 80)
        for mode in ("clamp", "sized"):
            result, actions = schedule(mode)
            self.assertFalse(result["terminal"])
            self.assertTrue(all(x[-1][0] == 3000000 for x in actions))
        first = call("shared", "step0", CAP, 8_000_000, 90)
        self.assertEqual(
            allowances(
                "combined", False, False, 80_000_000, "step2", first, 25_000_000
            ),
            (3_000_000, 14_000_000, 15_000_000),
        )
        self.assertEqual(
            allowances("combined", False, True, 80_000_000, "step2", first, 25_000_000),
            (1, 1, 1),
        )

    def test_final_barrier(self):
        for seq in (SHORT, LONG):
            events = [
                {
                    "event": "proof",
                    "final_step": i,
                    "reason": "final",
                    "proof_allowance": p,
                    "verify_allowance": v,
                    "work": p,
                    "verify_work": v,
                    "guide_work": 0,
                }
                for i, (p, v) in enumerate(seq)
            ]
            self.assertEqual(steps(events, seq), events)
            for malformed in (
                events[::-1],
                events[:-1],
                [dict(events[0], guide_work=1), *events[1:]],
                [
                    *events[:-1],
                    dict(events[-1], verify_work=events[-1]["verify_allowance"] + 1),
                ],
            ):
                with self.assertRaises(ValueError):
                    steps(malformed, seq)

    def test_terminal_alias_binds_both_hashes(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            for k in ("physical", "paid"):
                path = root / k
                path.mkdir()
                (path / "witness.pb").write_bytes(b"identical tree")
                (path / "COMMIT.txt").write_bytes(b"identical commitment")
            witness = root / "paid/witness.pb"
            commitment = root / "paid/COMMIT.txt"
            sha = digest(witness)
            owner = digest(commitment)
            (root / "check.stdout").write_text(json.dumps({"source_file_sha256": sha}))
            (root / "request.json").write_text(
                json.dumps(
                    {
                        "arm": "shared",
                        "owner": owner,
                        "sequence": "128000/1000000,256000/1000000",
                        "limit": 5_000_000,
                    }
                )
            )
            paid = {
                "arm": "shared",
                "score": 90,
                "witness": str(witness),
                "literal": sha,
                "commit": owner,
            }
            proof = {
                "arm": "shared",
                "step": "terminal",
                "folder": str(root),
                "source": str(root / "physical/witness.pb"),
                "limit": 5_000_000,
            }
            self.assertEqual(bind(paid, [paid, proof])["source"], str(witness))
            for path in (witness, commitment):
                old = path.read_bytes()
                path.write_bytes(b"wrong owner")
                with self.assertRaises(ValueError):
                    bind(paid, [paid, proof])
                path.write_bytes(old)


if __name__ == "__main__":
    unittest.main()
