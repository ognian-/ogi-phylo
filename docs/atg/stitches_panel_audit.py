"""Independently reconstruct each schedule from commitments, paid observations and solver ledgers."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_owners import exposure
from frontier_actions import digest, ledger, read, require, table
from preserve_panel_owners import credential
from reach_panel_runs import pin
from repairs_panel_final import steps
from stitches_panel_plan import (
    BOOT,
    CAP,
    CASES,
    FINAL,
    FINISH,
    METHODS,
    MODES,
    PREDICT_NS,
    SHORT,
    VOTES,
)
from stitches_panel_stream import PANEL
from survive_predict import read_rows
from turns_panel_audit import expected_purse, itemize


def terminal_owner(winner, row, req):
    source = Path(row["source"])
    charged = Path(winner["witness"])
    verified = read(Path(row["folder"]) / "check.stdout")
    require(
        digest(source)
        == digest(charged)
        == winner["literal"]
        == verified["source_file_sha256"]
        and digest(source.parent / "COMMIT.txt")
        == digest(charged.parent / "COMMIT.txt")
        == winner["commit"]
        == req["owner"]
        and row["arm"] == winner["arm"] == req["arm"]
        and winner["score"] == row["score"],
        "unpaid final source",
    )
    return int(source != charged)


def split(names):
    return names.split(",") if names else []


def audit(r, spec, charges, orders, votes, probes, quotes, requests, menu):
    c, m, mode = r["case"], r["method"], r["mode"]
    decision = orders[c, "triple" if m in VOTES else m]
    starts = split(decision["prefix"])
    probes_to_buy = split(decision["continuation"])
    planned_tails = split(votes[c, m] if m in VOTES else decision["continuation"])
    require(
        probes_to_buy == split(r["continuation"])
        and planned_tails == split(r["tail"])
        and set(planned_tails) <= set(probes_to_buy),
        "changed decisions",
    )
    expected = [
        ("initial", "initial"),
        *((a, "step0") for a in starts),
        *((a, "step2") for a in probes_to_buy),
        *((a, "tail4") for a in planned_tails),
    ]
    paid = [x for _, x in charges]
    require(len({x["folder"] for x in paid}) == len(paid), "duplicate release")
    if m in VOTES or m == "triple":
        require(
            [x["folder"] for x in paid if x["step"] == "step2"] == probes, "unpaid vote"
        )
    trigger = int(spec["trigger"])
    reserve = FINAL * trigger
    funded = (menu + PREDICT_NS // len(CASES) + 79) // 80
    require(
        funded == int(r["fee"])
        and int(r["defer"]) == trigger
        and menu == int(r["menu_ns"])
        and int(r["fit_ns"]) == PREDICT_NS // len(CASES),
        "fee discrepancy",
    )
    entry = {}
    latest = {}
    total = funded
    veto = ""
    retry = False
    owned = 0
    aliases = 0
    terminal = paid[-1]["step"] == "terminal"
    search = paid[:-1] if terminal else paid
    pre = funded + sum(int(x["work"]) for x in search)
    floor = max(int(x["lower"]) for x in search)
    deferred = any(int(x["deferred"]) for x in search)
    if trigger:
        program = "short"
    elif mode == "finish":
        program = "finish" if floor and CAP - pre >= 8_000_000 else ""
    else:
        program = "short" if deferred and CAP - pre >= FINAL else ""
    require(
        terminal == bool(program)
        and program == r["program"]
        and floor == int(r["before_final"])
        and terminal == bool(int(r["terminal"])),
        "wrong terminal rule",
    )
    for i, (b, x) in enumerate(charges):
        a, s = x["arm"], x["step"]
        require(
            a == b["arm"]
            and s == b["step"]
            and c == x["case"]
            and i == int(b["index"]),
            "charge drift",
        )
        req = requests[x["folder"]]
        room = CAP - total - reserve
        if s == "terminal":
            winner = min(search, key=lambda q: int(q["score"]))
            require(i == len(paid) - 1, "early final")
            aliases = terminal_owner(winner, x, req)
            owner = winner["commit"]
            limit = FINAL if program == "short" else 8_000_000
            quote = limit
            purse = (
                [384_000, 1_000_000, 2_000_000]
                if program == "short"
                else [3_000_000, 1_000_000, 1_000_000]
            )
            require(
                req["sequence"]
                == (
                    "128000/1000000,256000/1000000"
                    if program == "short"
                    else "3000000/1000000"
                )
                and r["final_work"] == x["work"]
                and r["final_lower"] == x["lower"],
                "terminal command",
            )
        elif s == "initial":
            require(i == 0, "extra initialization")
            limit = BOOT
            owner = spec["source_sha"]
            quote = 0
            purse = [3_000_000, 59_000_000, 60_000_000]
        else:
            require(
                (a, s) == expected[i]
                and room >= 12_000_000
                and (i == 1 or int(paid[i - 1]["complete"])),
                "unfunded search",
            )
            limit = room
            owner = paid[0]["commit"] if s == "step0" else latest[a]
            quote = int(
                quotes[c, a][
                    {
                        "step0": "opening",
                        "step2": "deadline_first",
                        "tail4": "deadline_tail",
                    }[s]
                ]
            )
            automatic = mode == "combined" and (s == "tail4" or m not in VOTES)
            if s == "step0":
                entry[a] = x
            short = room < quote and not trigger and (automatic or s == "step0")
            if short:
                require(owned, "uncovered retry")
                retry = True
                if s != "step0" and not veto:
                    veto = f"{a}/{s}"
            skip = trigger or (short if s == "step0" else not automatic or retry)
            require(
                skip == int(x["deferred"]) and (s == "step0" or trigger or owned),
                "suppression",
            )
            purse = expected_purse(room, "sized", s, a, entry, quote, skip)
        require(
            req["owner"] == owner and req["purse"] == purse and req["limit"] == limit,
            "ancestry or verification changed",
        )
        require(
            int(b["limit"]) == limit <= CAP - total
            and int(b["estimate"]) == quote
            and int(b["before"]) == total
            and int(b["bill"]) == int(x["work"]) <= limit,
            "unpaid charge",
        )
        total += int(x["work"])
        owned = max(owned, int(x["lower"]))
        require(total == int(b["after"]) <= CAP, "overrun")
        latest[a] = x["commit"]
    count = len(search)
    residual = CAP - pre - reserve
    if r["stop"]:
        status, a, s = r["stop"].split("/")
        if status == "partial":
            require(
                expected[count - 1] == (a, s) and not int(search[-1]["complete"]),
                "partial mismatch",
            )
        else:
            require(
                (a, s) == expected[count]
                and status in {"guard", "minimum"}
                and residual < 12_000_000,
                "invalid stop",
            )
    else:
        require(count == len(expected), "missing calls")
    require(r["veto"] == veto and int(r["retry"]) == int(retry), "veto mismatch")
    winner, proof, kept, retained = exposure(paid, planned_tails)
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
    require(
        all(
            sum(x["step"] == s for x in paid) == int(r[k])
            for s, k in [("step2", "probe_count"), ("tail4", "tail_count")]
        ),
        "count drift",
    )
    if r["proof"]:
        n, sha = credential(Path(r["proof"]), spec["alignment"], spec["reference"])
        require(n == owned, "credential invalid")
    else:
        sha = ""
        require(owned == 0, "missing owner")
    return {
        "case": c,
        "method": m,
        "mode": mode,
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
        "terminal_alias": aliases,
    }


def key(x):
    return x["case"], x["method"], x["mode"]


def run(d, stage, check):
    root = d / "panel" / stage
    pins = [
        root / "summary.json",
        root / "lock.json",
        d / "race/lock.json",
        d / "race/probe.json",
        d / "panel/probe-start.json",
        d / "panel/four.json",
    ]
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
            steps(
                ledger(Path(f) / "run"), SHORT if int(r["limit"]) == FINAL else FINISH
            )
        marks.extend(partial)
    orders = {(r["case"], r["method"]): r for r in read_rows(d / "race/decisions.tsv")}
    votes = {
        (r["case"], r["method"]): r["continuation"]
        for r in read_rows(d / "race/tails.tsv")
    }
    probes = defaultdict(list)
    for x in read_rows(d / "panel/four.tsv"):
        probes[x["case"]].append(x["folder"])
    quotes = defaultdict(dict)
    for x in read_rows(d / "race/entries.tsv") + read_rows(d / "race/expenses.tsv"):
        quotes[x["case"], x["arm"]].update(x)
    usage = defaultdict(list)
    for b in read_rows(root / "usages.tsv"):
        usage[key(b)].append((b, lookup[b["folder"]]))
    require(
        {x["folder"] for batch in usage.values() for _, x in batch} == set(lookup),
        "unbilled calls",
    )
    required = (
        {(c, m, "finish") for c in CASES for m in METHODS}
        if stage == "live"
        else {(c, m, t) for c in CASES for m in PANEL for t in MODES}
    )
    require(set(usage) == required, "coverage")
    owners = []
    for r in read_rows(root / "results.tsv"):
        c = r["case"]
        owners.append(
            audit(
                r,
                specs[c],
                usage[key(r)],
                orders,
                votes,
                probes[c],
                quotes,
                requests,
                menu[c],
            )
        )
    require(
        len(owners) == len({key(r) for r in owners}) == len(required),
        "missing endpoints",
    )
    files = []
    for tag, data in [("marks", marks), ("owners", owners)]:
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
