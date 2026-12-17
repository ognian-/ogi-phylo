"""Small deterministic tests for scheduling windows, censoring and proof ownership."""

import json
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from frontier_actions import digest
from repairs_panel_tests import call
from stitches_panel_audit import terminal_owner
from stitches_panel_plan import BOOT, CAP, FINAL, FINISH, SHORT
from stitches_panel_runs import settle, terminal_program


class MockBuyer:
    def __init__(self):
        self.purchases = []

    def buy(self, arm, step, owner, limit, purse):
        self.purchases.append((step, arm, limit, purse))
        return call(arm, step, limit, 100, owner["score"] - 1, skip=purse == (1, 1, 1))

    def terminal(self, winner, sequence):
        limit = FINAL if sequence == SHORT else 8_000_000
        self.purchases.append(("terminal", winner["arm"], limit, sequence))
        return call(winner["arm"], "terminal", limit, 40, winner["score"], 70)


def run(
    mode="finish",
    method="strict",
    room=34_000_000,
    trigger=False,
    veto=False,
    probes_only=False,
    unbought=False,
):
    buyer = MockBuyer()
    initial = call("initial", "initial", BOOT, 30_000_000, 100, 0 if trigger else 80)
    initial["unresolved"] = int(trigger)
    reserve = FINAL if trigger else 0
    hot = ["shared", "compensation", "none"]
    funds = CAP - 1 - initial["work"] - reserve
    starts = []
    for i, a in enumerate(hot):
        work = (funds - room) // (len(hot) - i)
        starts.append(call(a, "step0", funds, work, 90 + i, 0, trigger))
        funds -= work
    orders = hot[:2] if method == "double" and not trigger else hot
    tails = (
        hot
        if trigger
        else ["shared", "none"]
        if method == "strict" or unbought
        else orders
    )
    opened = {
        "initial": initial,
        "records": starts,
        "stop": "",
        "fee": 1,
        "reserve": reserve,
    }
    decision = {
        "case": "fixture",
        "method": method,
        "prefix": ",".join(hot),
        "continuation": ",".join(orders),
    }
    expenses = {
        a: {
            "opening": 1,
            "deadline_first": 50_000_000 if veto else 1,
            "deadline_tail": 1,
        }
        for a in hot
    }
    details = settle(
        buyer,
        opened,
        decision,
        {"fee": 1, "menu_ns": 80, "fit_ns": 0},
        expenses,
        mode,
        method,
        tails,
        probes_only,
    )
    return details, buyer.purchases


class Timing(unittest.TestCase):
    def test_terminal_boundaries(self):
        for money, expected in [(7_999_999, ()), (8_000_000, FINISH)]:
            self.assertEqual(
                terminal_program(False, "finish", True, 123, money), expected
            )
        self.assertEqual(terminal_program(False, "finish", True, 0, 8_000_000), ())
        self.assertEqual(terminal_program(True, "finish", True, 0, 0), SHORT)
        self.assertEqual(terminal_program(False, "short", True, 200, FINAL), SHORT)
        self.assertEqual(terminal_program(False, "combined", False, 200, FINAL), ())

    def test_trigger(self):
        (_, result), purchases = run(trigger=True)
        self.assertEqual(len(purchases), 7)
        self.assertTrue(all(x[-1] == (1, 1, 1) for x in purchases[:-1]))
        self.assertEqual(purchases[-1][-1], SHORT)
        self.assertEqual(result["lower"], 70)
        self.assertEqual(result["used"], CAP - 34_000_000 - FINAL + 640)

    def test_buy_third_discard_second(self):
        (usage, r), paid = run()
        self.assertEqual(
            [x[1] for x in paid],
            ["shared", "compensation", "none", "shared", "none", "shared"],
        )
        self.assertEqual(paid[-1][-1], FINISH)
        self.assertEqual(
            (r["proof"], r["witness"]), ("initial/initial", "shared/tail4")
        )
        self.assertEqual(usage[-1]["after"], CAP - 34_000_000 + 540)
        self.assertEqual(r["before_final"], r["lower"])

    def test_censoring(self):
        (_, r), paid = run(room=12_000_000)
        self.assertEqual(r["stop"], "minimum/compensation/step2")
        self.assertEqual([x[0] for x in paid], ["step2", "terminal"])
        (_, r), paid = run(room=7_999_999)
        self.assertEqual((r["stop"], paid), ("minimum/shared/step2", []))

    def test_no_unpaid_vote(self):
        with self.assertRaises(ValueError):
            run(method="double", unbought=True)
        (_, r), paid = run(method="double")
        self.assertEqual((r["probe_count"], len(paid)), (2, 5))

    def test_fork(self):
        (_, info), probe = run(probes_only=True)
        (_, _r), paid = run(mode="combined")
        self.assertEqual(paid[:3], probe)
        self.assertEqual(info["remaining"], 34_000_000 - 300)
        self.assertTrue(all(x[-1][0] == 3_000_000 for x in paid[3:5]))
        self.assertEqual(paid[-1][-1], SHORT)

    def test_sized_until_veto(self):
        (_, r), paid = run(method="double", mode="combined")
        self.assertTrue(all(x[-1][0] == 3_000_000 for x in paid))
        self.assertEqual(r["terminal"], 0)
        (_, r), paid = run(method="double", mode="combined", veto=True)
        self.assertTrue(all(x[-1] == (1, 1, 1) for x in paid[:-1]))
        self.assertEqual(r["veto"], "shared/step2")
        self.assertEqual(paid[-1][-1], SHORT)

    def test_reuse_identity(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            for k in ("physical", "paid"):
                path = root / k
                path.mkdir()
                (path / "witness.pb").write_bytes(b"tree")
                (path / "COMMIT.txt").write_bytes(b"commitment")
            w = root / "paid/witness.pb"
            p = root / "paid/COMMIT.txt"
            (root / "check.stdout").write_text(
                json.dumps({"source_file_sha256": digest(w)})
            )
            req = {"arm": "none", "owner": digest(p)}
            winner = {
                "arm": "none",
                "score": "42",
                "witness": str(w),
                "literal": digest(w),
                "commit": digest(p),
            }
            proof = {
                "arm": "none",
                "score": "42",
                "folder": str(root),
                "source": str(root / "physical/witness.pb"),
            }
            self.assertEqual(terminal_owner(winner, proof, req), 1)
            for file in (p, w):
                old = file.read_bytes()
                file.write_bytes(b"changed")
                with self.assertRaises(ValueError):
                    terminal_owner(winner, proof, req)
                file.write_bytes(old)


if __name__ == "__main__":
    unittest.main()
