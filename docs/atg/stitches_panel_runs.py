"""Transactional calendar for paid job-four probes and alternative proof clocks."""

from pathlib import Path

from cursors_panel_native import MINIMUM
from frontier_actions import read, require
from repairs_panel_final import final, purse
from stitches_panel_native import Cashier
from stitches_panel_plan import BOOT, CAP, FINAL, FINISH, SHORT, VOTES
from turns_panel_stream import calendar, scope

EXTRA = 8_000_000


class Purchases(Cashier):
    def terminal(self, winner, sequence):
        limit = FINAL if sequence == SHORT else EXTRA
        key = winner["arm"], "terminal", winner["commit"], limit, purse(sequence)
        if key not in self.cache:
            self.cache[key] = final(
                self,
                self.root / f"{len(self.cache):03d}-winner",
                winner,
                limit,
                sequence,
            )
        return self.cache[key]

    def reuse(self, records):
        for row in records:
            p = read(Path(row["folder"]) / "request.json")
            key = p["arm"], p["step"], p["owner"], p["limit"], tuple(p["purse"])
            require(key not in self.cache or self.cache[key] == row, "cache collision")
            self.cache[key] = row


def terminal_program(trigger, mode, deferred, owned, room):
    if trigger:
        return SHORT
    if mode == "finish":
        return FINISH if owned and room >= EXTRA else ()
    return SHORT if deferred and room >= FINAL else ()


def settle(
    buyer, opened, decision, fees, expenses, mode, method, tails, probes_only=False
):
    """Use only the policy's own receipts and paid openings. The cashier enforces each cap."""
    initial = opened["initial"]
    starts, keep, stop = calendar(opened, decision)
    case = decision["case"]
    trigger = bool(initial["unresolved"])
    fee = int(fees["fee"])
    reserve = opened["reserve"]
    require(
        fee == int(opened["fee"]) and reserve == int(trigger) * FINAL, "fee mismatch"
    )
    require(
        len(tails) == len(set(tails)) and set(tails) <= set(keep),
        "unearned continuation",
    )
    prefix = {r["arm"]: r for r in starts}
    latest = prefix.copy()
    rows = [initial, *starts]
    retry = bool(any(r["deferred"] for r in starts) and not trigger)
    veto = ""

    def room():
        return CAP - fee - reserve - sum(r["work"] for r in rows)

    for step, k, arms in [
        ("step2", "deadline_first", keep),
        ("tail4", "deadline_tail", tails),
    ]:
        for a in arms:
            if stop:
                break
            limit = room()
            quote = int(expenses[a][k])
            if limit < MINIMUM:
                stop = f"minimum/{a}/{step}"
                break
            # At the strict timing fork the fourth jobs have already been
            # purchased deferred. Resume ordinary sized checks only on tails.
            sized = mode == "combined" and (method not in VOTES or step == "tail4")
            if sized and limit < quote and not trigger:
                if not veto:
                    veto = f"{a}/{step}"
                require(max(r["lower"] for r in rows), "unowned veto")
                retry = True
            require(trigger or max(r["lower"] for r in rows), "unowned deferral")
            budget = (
                (1, 1, 1)
                if trigger or retry or not sized
                else scope(limit, step, "sized", False, prefix[a], quote)
            )
            row = buyer.buy(a, step, latest[a], limit, budget)
            latest[a] = row
            rows.append(row)
            if not row["complete"]:
                stop = f"partial/{a}/{step}"
        if probes_only:
            probe = rows[1 + len(starts) :]
            return probe, {
                "case": case,
                "order": ",".join(keep),
                "remaining": room(),
                "stop": stop,
                "trigger": int(trigger),
            }
    winner = min(rows, key=lambda x: x["score"])
    owned = max(r["lower"] for r in rows)
    program = terminal_program(
        trigger, mode, any(r["deferred"] for r in rows), owned, room()
    )
    if program:
        row = buyer.terminal(winner, program)
        require(
            row["score"] == winner["score"] and row["arm"] == winner["arm"],
            "terminal changed price",
        )
        rows.append(row)
    proof = max(rows, key=lambda x: x["lower"])
    used = fee
    usage = []
    for i, r in enumerate(rows):
        a, s = r["arm"], r["step"]
        amount = (
            BOOT if not i else r["limit"] if s == "terminal" else CAP - used - reserve
        )
        estimate = (
            0
            if not i
            else amount
            if s == "terminal"
            else expenses[a][
                {
                    "step0": "opening",
                    "step2": "deadline_first",
                    "tail4": "deadline_tail",
                }[s]
            ]
        )
        require(
            r["work"] <= r["limit"] == amount and used + amount <= CAP,
            "unaffordable purchase",
        )
        usage.append(
            {
                "case": case,
                "method": method,
                "mode": mode,
                "index": i,
                "arm": a,
                "step": s,
                "before": used,
                "estimate": int(estimate),
                "limit": amount,
                "folder": r["folder"],
                "bill": r["work"],
                "after": used + r["work"],
            }
        )
        used += r["work"]
    require(0 <= proof["lower"] <= winner["score"] and used <= CAP, "endpoint mismatch")
    result = {
        "case": case,
        "method": method,
        "mode": mode,
        "defer": int(trigger),
        "continuation": ",".join(keep),
        "tail": ",".join(tails),
        "stop": stop,
        "menu_ns": fees["menu_ns"],
        "fit_ns": fees["fit_ns"],
        "fee": fee,
        "calls": len(rows),
        "used": used,
        "room": CAP - used,
        "start": initial["score"],
        "initial_lower": initial["lower"],
        "score": winner["score"],
        "witness": winner["witness"],
        "owner": winner["arm"],
        "lower": proof["lower"],
        "proof": proof["proof"],
        "proof_owner": proof["arm"] if proof["proof"] else "",
        **{
            k: sum(r[k] for r in rows)
            for k in (
                "jobs",
                "proof_work",
                "verify_work",
                "producer_work",
                "coordinate",
                "solve_cpu",
                "check_cpu",
                "attempts",
                "verified",
            )
        },
        "veto": veto,
        "retry": int(retry),
        "terminal": int(bool(program)),
        "program": "short" if program == SHORT else "finish" if program else "",
        "probe_count": sum(r["step"] == "step2" for r in rows),
        "tail_count": sum(r["step"] == "tail4" for r in rows),
        "before_final": owned,
        "final_work": rows[-1]["work"] if program else 0,
        "final_lower": rows[-1]["lower"] if program else 0,
    }
    return usage, result
