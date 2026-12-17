"""Exploratory composition of locked short steering choices and actual proof owners."""

import argparse
from itertools import product
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from futures_rights import cost
from reversals_retry import CAP, ORDER, RESERVE, key
from reversals_steer_grade import opens
from reversals_steer_open import GATES
from reversals_steer_review import METHODS, code
from stitches_rights import collection, owner, save


def choose(vote, choice, gate, rule):
    first, last = int(choice["first"]), int(choice["last"])
    require(
        first in (0, 1)
        and last in (0, 1)
        and choice["fixed"] == code(1, first, first)
        and choice["adaptive"] == code(1, first, last),
        "unpaid branch",
    )
    buy = int(opens(vote, gate))
    require(buy in (0, 1), "invalid decision")
    return buy, choice[rule] if buy else "tbr24"


def run(root, check):
    q = root / "retry"
    steer, panel = root / "steer", root / "panel"
    pins = [
        q / "ready.json",
        q / "old.json",
        panel / "paid.json",
        steer / "decisions.json",
        steer / "lock.json",
    ]
    for f in pins:
        verify_pins(f)
    menu = collection(steer, "votes")
    entry = collection(panel / "rights", "entry/timing")
    gate_fee = (int(read_rows(steer / "timing.tsv")[0]["work"]) + 79) // 80
    choices, fees = [
        {(*owner(r), r["method"]): r for r in read_rows(steer / f"{n}.tsv")}
        for n in ("choices", "fees")
    ]
    runs = {key(r): r for r in read_rows(q / "routes.tsv")}
    blocks = {(*key(r), int(r["step"])): r for r in read_rows(q / "proofs.tsv")}
    arms = {key(r): r for r in read_rows(panel / "live.tsv")}
    require(
        len(menu) == len(entry) == 80
        and len(runs) == len(arms) == 400
        and len(choices) == len(fees) == 320
        and len(blocks) == 1200,
        "missing logs",
    )
    for k, r in runs.items():
        a = arms[k]
        require(
            r["regular"] == a["floor"]
            and r["price"] == a["price"]
            and r["regular_work"] == a["total"],
            "fresh panel",
        )
        require(r["same"] == "1" and r["misses"] == "0", "trajectory mismatch")
        for mode in ("regular", "compact", "retry"):
            require(
                int(r[mode]) <= int(r["price"]) and int(r[mode + "_work"]) <= CAP,
                "bound or charge",
            )
    details, totals = [], []
    for group, method, gate, rule in product(
        ("base", "multi"),
        METHODS,
        ("never", "always", *GATES, "positive"),
        ("fixed", "adaptive"),
    ):
        labels = {"group": group, "method": method, "gate": gate, "rule": rule}
        rows = []
        for k in sorted(menu):
            if k[0] != group:
                continue
            choice = choices[*k, method]
            bought, policy = choose(menu[k], choice, gate, rule)
            fee = fees[*k, method]
            measured = (
                cost(entry[k])
                + gate_fee
                + bought * (int(fee["initial"]) + int(fee["extra"]))
            )
            require(measured <= RESERVE, "steering reserve")
            r = runs[*k, policy]
            t = [blocks[*k, policy, j] for j in range(3)]
            price = int(r["price"])
            lower = int(r["compact"])
            rows.append(
                {
                    **labels,
                    "case": k[1],
                    "policy": policy,
                    "bought": bought,
                    "changed": int(bought and policy != choice["fixed"]),
                    "fee_check": measured,
                    "price": price,
                    "tbr_saving": int(runs[*k, "tbr24"]["price"]) - price,
                    **{
                        name: int(r[name])
                        for name in (
                            "regular",
                            "compact",
                            "gain",
                            "retry",
                            "regular_work",
                            "compact_work",
                            "delta",
                            "retry_work",
                            "retry_calls",
                            "retry_ok",
                        )
                    },
                    "gap": price - lower,
                    "wins": int(int(r["gain"]) > 0),
                    "losses": int(int(r["gain"]) < 0),
                    "emitted": sum(a["mode"] == "compact" for a in t),
                    "full": sum(a["mode"] == "full" for a in t),
                    "failed_before": sum(int(a["verified_before"]) == 0 for a in t),
                    "failed_after": sum(int(a["verified_after"]) == 0 for a in t),
                    "production": sum(int(a["production"]) for a in t),
                    "old_verify": sum(int(a["old_verify"]) for a in t),
                    "new_verify": sum(int(a["new_verify"]) for a in t),
                }
            )
        require(len(rows) == (64 if group == "base" else 16), "roster")
        details.extend(rows)
        totals.append(
            {
                **labels,
                "n": len(rows),
                **{
                    name: sum(r[name] for r in rows)
                    for name, val in rows[0].items()
                    if isinstance(val, int)
                },
                "max_fee_check": max(r["fee_check"] for r in rows),
                "max_work": max(r["compact_work"] for r in rows),
                **{"used_" + p: sum(r["policy"] == p for r in rows) for p in ORDER},
            }
        )
    for name, data in (("mixed_routes", details), ("mixed", totals)):
        f = q / f"{name}.tsv"
        save(f, data, check)
        pins.append(f)
    seal(q / "mixed.json", [Path(__file__).resolve(), *pins], check)
    print(
        "summaries",
        len(totals),
        "owner references",
        len(details),
        "max observed fee",
        max(r["fee_check"] for r in details),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
