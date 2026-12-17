"""Reconcile paths, proof identities and each prospective purchase from ledger receipts."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_owners import exposure, verify_call
from directed_oracle import native as load_graph
from directed_oracle import parse_tree
from frontier_actions import digest, ledger, read, require, table
from preserve_panel_owners import credential
from reach_panel_runs import pin
from survive_predict import read_rows
from turns_panel_native import initial
from turns_panel_plan import BOOT, CAP, CASES, PREDICT_NS


def itemize(call, spec, offers):
    folder = Path(call["folder"])
    run = folder / "run"
    if call["step"] == "initial":
        g = load_graph(Path(spec["source"]))
        expected = initial(spec, (g.reference, parse_tree(g, literal=True)[0]))
        require(
            {k: str(v) for k, v in expected.items()} == call, "initial charge changed"
        )
        request = {
            "limit": BOOT,
            "owner": spec["source_sha"],
            "purse": [3000000, 59000000, 60000000],
        }
    else:
        request = verify_call(call, spec, offers)
    evidence = read(folder / "check.stdout")["evidence"]
    owned = {x["dir"]: x for x in evidence}
    config = read(run / "RESULT.json")["settings"]
    require(
        request["purse"]
        == [int(call[k]) for k in ("cap", "first", "purse")]
        == [
            config[k] for k in ("proof_total_work", "verify_work", "verify_total_work")
        ],
        "proof purse",
    )
    # Price the calls at each independent commit and each proof verdict.
    marks = []
    spent = lower = score = jobs = 0
    for e in ledger(run):
        if e["event"] == "commit":
            require(spent < e["online_used"], "nonincreasing publication debit")
            spent = e["online_used"]
            score = e["total"]
            jobs = e["jobs"]
            event = e["reason"]
            path = run / e["snapshot"] / "witness.pb"
        elif e["event"] == "proof":
            spent += e["work"] + e["guide_work"] + e["verify_work"]
            event = e["stop"]
            path = run / e["dir"] / "proof.txt" if e["verified"] else None
            if path:
                lower = max(lower, owned[e["dir"]]["lower_bound"] or 0)
                require(digest(path) == owned[e["dir"]]["proof_sha256"], "bad evidence")
            else:
                require(
                    e["dir"] not in owned and e["lower_bound"] is None, "failed claim"
                )
        else:
            continue
        require(lower <= score and spent <= request["limit"], "invalid publication")
        marks.append(
            {
                "case": call["case"],
                "folder": str(folder),
                "arm": call["arm"],
                "step": call["step"],
                "event": event,
                "jobs": jobs,
                "spent": spent,
                "score": score,
                "lower": lower,
                "artifact": str(path) if path else "",
            }
        )
    require(
        (spent, lower, score, jobs)
        == tuple(int(call[k]) for k in ("work", "lower", "score", "jobs")),
        "terminal bill changed",
    )
    return request, marks


def expected_purse(cap, mode, kind, arm, entry, quote, skip):
    if skip:
        return [1, 1, 1]
    total = min(60_000_000, cap // 2 - 3_000_000)
    if mode == "sized" and kind in ("step2", "tail4"):
        cost = entry[arm]
        structural = (
            int(cost["work"]) - int(cost["proof_work"]) - int(cost["verify_work"])
        )
        first = quote - structural * (2 if kind == "tail4" else 1) - 3_000_000
        total = min(total, max(2_000_000, first + 1_000_000))
    return [3_000_000, total - 1_000_000, total]


def audit(r, spec, orders, quotes, usage, lookup, requests, menu, primary):
    case, m = r["case"], r["method"]
    mode = "defer" if primary else m
    plan = orders[case, m if primary else "linear"]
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
    reserve = 5_000_000 * trigger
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
            limit = reserve if trigger else room
            quote = limit
            purse = (
                [128000, 1000000, 1000000]
                if trigger
                else expected_purse(limit, mode, s, a, entry, quote, False)
            )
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
            skip = trigger or (short if s == "step0" else mode == "defer" and retry)
            purse = expected_purse(room, mode, s, a, entry, quote, skip)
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
        == bool(trigger or (mode == "defer" and retry and residual >= 12_000_000)),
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
    menu = {r["case"]: int(r["process_ns"]) for r in read_rows(d / "paired/cost.tsv")}
    offers = {(r["case"], r["method"]): r for r in read_rows(d / "paired/offers.tsv")}
    lookup = {r["folder"]: r for r in read_rows(root / "calls.tsv")}
    requests = {}
    marks = []
    for f, r in lookup.items():
        requests[f], partial = itemize(r, specs[r["case"]], offers)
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
    required = (
        set(orders)
        if primary
        else {(c, m) for c in CASES for m in ("guard", "clamp", "sized", "defer")}
    )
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
