"""Reconcile paths, proof identities and each prospective purchase from ledger receipts."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_owners import exposure
from frontier_actions import digest, ledger, require, table
from preserve_panel_owners import credential
from reach_panel_runs import pin
from repairs_panel_final import steps
from repairs_panel_plan import (
    BOOT,
    CAP,
    CASES,
    CHAMPION,
    FINAL,
    MODES,
    PREDICT_NS,
    SHORT,
)
from survive_predict import read_rows
from turns_panel_audit import expected_purse, itemize


def audit(r, spec, orders, quotes, usage, lookup, requests, menu, primary):
    case, m = r["case"], r["method"]
    mode = "combined" if primary else m
    plan = orders[case, m if primary else CHAMPION]
    route = plan["continuation"].split(",") if plan["continuation"] else []
    starts = plan["prefix"].split(",") if plan["prefix"] else []
    require(plan["continuation"] == r["continuation"], "different policy")
    expected = [
        ("initial", "initial"),
        *((a, "step0") for a in starts),
        *((a, s) for s in ("step2", "tail4") for a in route),
    ]
    paid = [lookup[b["folder"]] for b in usage]
    terminal = paid[-1]["step"] == "terminal"
    trigger = int(spec["trigger"])
    reserve = FINAL * trigger
    funded = (menu + PREDICT_NS // len(CASES) + 79) // 80
    require(funded == int(r["fee"]) and int(r["defer"]) == trigger, "unpaid overhead")
    entry = {}
    latest = {}
    total = funded
    veto = ""
    retry = False
    owned = 0

    def forecast(a, s):
        k = {"step0": "opening", "step2": "deadline_first", "tail4": "deadline_tail"}[s]
        return int(quotes[case, a][k])

    for i, (x, b) in enumerate(zip(paid, usage, strict=True)):
        a, s = x["arm"], x["step"]
        require(
            a == b["arm"]
            and s == b["step"]
            and case == x["case"]
            and i == int(b["index"]),
            "call identity",
        )
        req = requests[x["folder"]]
        room = CAP - total - reserve
        if s == "terminal":
            best = min(paid[:i], key=lambda item: int(item["score"]))
            require(
                i == len(paid) - 1
                and x["source"] == best["witness"]
                and s == paid[-1]["step"]
                and x["score"] == best["score"],
                "misplaced final proof",
            )
            owner = best["commit"]
            limit = FINAL
            quote = FINAL
            purse = [384000, 1000000, 2000000]
        elif s == "initial":
            require(i == 0, "extra bootstrap")
            limit = BOOT
            owner = spec["source_sha"]
            quote = 0
            purse = [3000000, 59000000, 60000000]
        else:
            require((a, s) == expected[i] and room >= 12_000_000, "unplanned dispatch")
            limit = room
            owner = paid[0]["commit"] if s == "step0" else latest[a]
            quote = forecast(a, s)
            short = room < quote and not trigger
            if short:
                require(
                    owned and (mode != "guard" or s == "step0"), "unauthorized retry"
                )
                retry = True
                if s != "step0" and not veto:
                    veto = f"{a}/{s}"
            if s == "step0":
                entry[a] = x
            skip = trigger or (
                short
                if s == "step0"
                else mode == "full" or (mode in ("combined", "defer") and retry)
            )
            purse = expected_purse(
                room, "sized" if mode == "combined" else mode, s, a, entry, quote, skip
            )
        require(
            req["owner"] == owner and req["purse"] == purse and req["limit"] == limit,
            "ancestry or verification altered",
        )
        require(
            int(b["limit"]) == limit <= CAP - total
            and int(b["estimate"]) == quote
            and int(b["before"]) == total
            and int(b["bill"]) == int(x["work"]) <= limit,
            "debit",
        )
        total += int(x["work"])
        owned = max(owned, int(x["lower"]))
        require(total == int(b["after"]) <= CAP, "portfolio overspend")
        latest[a] = x["commit"]
    count = len(paid) - int(terminal)
    residual = CAP - total + (int(paid[-1]["work"]) if terminal else 0) - reserve
    if r["stop"]:
        status, a, s = r["stop"].split("/")
        if status == "partial":
            require(
                expected[count - 1] == (a, s) and not int(paid[count - 1]["complete"]),
                "complete call censored",
            )
        else:
            require((a, s) == expected[count], "wrong stop")
            if status == "minimum":
                require(residual < 12_000_000, "room for next dispatch")
            else:
                require(
                    status == "guard" and residual < max(12_000_000, forecast(a, s)),
                    "forecast stop",
                )
                if not veto and s != "step0":
                    veto = f"{a}/{s}"
    else:
        require(count == len(expected), "missing calls")
    require(
        terminal
        == bool(
            trigger or (any(int(x["deferred"]) for x in paid) and residual >= FINAL)
        ),
        "unsettled final proof",
    )
    require(r["veto"] == veto and int(r["retry"]) == int(retry), "missed intervention")
    winner, proof, kept, retained = exposure(paid, route)
    require(
        total == int(r["used"])
        and int(r["calls"]) == len(paid)
        and owned == int(r["lower"]) <= int(r["score"])
        and winner["score"] == r["score"]
        and winner["witness"] == r["witness"]
        and proof["proof"] == r["proof"],
        "owner drift",
    )
    require(
        all(
            sum(int(x[k]) for x in paid) == int(r[k])
            for k in (
                "jobs",
                "attempts",
                "verified",
                "producer_work",
                "proof_work",
                "verify_work",
                "coordinate",
            )
        ),
        "unpaid jobs",
    )
    if r["proof"]:
        n, sha = credential(Path(r["proof"]), spec["alignment"], spec["reference"])
        require(n == owned, "different proof")
    else:
        sha = ""
        require(owned == 0, "proof missing")
    return {
        "case": case,
        "method": m,
        "charged": total,
        "score": r["score"],
        "lower": owned,
        "retained_upper": kept,
        "retained_lower": retained,
        "upper_saved": kept - int(r["score"]),
        "proof_saved": owned - retained if retained else 0,
        "proof_recovered": int(not retained and bool(owned)),
        "cross_owner": int(bool(owned) and proof["folder"] != winner["folder"]),
        "witness_sha": winner["literal"],
        "proof_sha": sha,
    }


def run(d, stage, check):
    root = d / "panel" / stage
    pins = [root / "summary.json", root / "lock.json", d / "race/lock.json"]
    for path in pins:
        pin(path)
    specs = {r["case"]: r for r in read_rows(d / "panel/roster.tsv")}
    menu = {
        r["case"]: int(r["process_ns"]) for r in read_rows(d / "panel/paired/cost.tsv")
    }
    offers = {
        (r["case"], r["method"]): r for r in read_rows(d / "panel/paired/offers.tsv")
    }
    lookup = {r["folder"]: r for r in read_rows(root / "calls.tsv")}
    requests = {}
    marks = []
    for f, r in lookup.items():
        requests[f], partial = itemize(r, specs[r["case"]], offers)
        if r["step"] == "terminal":
            steps(ledger(Path(f) / "run"), SHORT)
        marks.extend(partial)
    orders = {(r["case"], r["method"]): r for r in read_rows(d / "race/decisions.tsv")}
    quotes = defaultdict(dict)
    for r in read_rows(d / "race/entries.tsv") + read_rows(d / "race/expenses.tsv"):
        quotes[r["case"], r["arm"]].update(r)
    usage = defaultdict(list)
    for b in read_rows(root / "usages.tsv"):
        usage[b["case"], b["method"]].append(b)
    require(
        {b["folder"] for batch in usage.values() for b in batch} == set(lookup),
        "unbilled calls",
    )
    primary = stage == "live"
    required = set(orders) if primary else {(c, m) for c in CASES for m in MODES}
    require(set(usage) == required, "coverage")
    owners = [
        audit(
            r,
            specs[r["case"]],
            orders,
            quotes,
            usage[r["case"], r["method"]],
            lookup,
            requests,
            menu[r["case"]],
            primary,
        )
        for r in read_rows(root / "results.tsv")
    ]
    require(
        len(owners) == len({(r["case"], r["method"]) for r in owners}) == len(required),
        "missing endpoints",
    )
    files = []
    for tag, data in (("marks", marks), ("owners", owners)):
        path = root / (tag + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
    seal(
        root / "audit.json",
        [
            *pins,
            *files,
            Path(__file__),
            Path(__file__).with_name("cursors_panel_owners.py"),
            Path(__file__).with_name("turns_panel_audit.py"),
        ],
        check,
    )
    print(stage, len(owners), len(marks), digest(root / "audit.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("stage", choices=["live", "control"])
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.stage, args.check)
