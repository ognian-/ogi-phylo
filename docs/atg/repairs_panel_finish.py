"""Exploratory one-shot terminal verification on ordinary full-deferral winners."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from geo_actions import affinity
from preserve_panel_owners import credential
from reach_panel_runs import pin
from repairs_panel_final import final
from repairs_panel_native import Cashier
from repairs_panel_plan import CAP, CASES
from survive_predict import read_rows
from turns_panel_audit import itemize
from turns_panel_native import workers

FINISH = ((3_000_000, 1_000_000),)
LIMIT = 8_000_000


def purchase(d, root, row, charges, spec, cpu, check):
    c = spec["case"]
    calls = [r for r in charges if r["step"] != "terminal"]
    winner = min(calls, key=lambda x: int(x["score"]))
    old = max(calls, key=lambda x: int(x["lower"]))
    base = int(row["fee"]) + sum(int(x["work"]) for x in calls)
    ordinary = not int(spec["trigger"])
    ordinary_owner = int(old["lower"])
    require(
        row["witness"] == winner["witness"]
        and int(row["used"])
        == base + sum(int(x["work"]) for x in charges if x["step"] == "terminal")
        and bool(ordinary_owner) == ordinary,
        "changed prefix or owner",
    )
    eligible = ordinary and base + LIMIT <= CAP
    extra = None
    if eligible:
        buyer = Cashier(d, spec, {}, cpu, check, "finish")
        extra = final(buyer, root / c, winner, LIMIT, FINISH)
        req, _ = itemize(extra, spec, {})
        require(
            req["owner"] == winner["commit"]
            and extra["source"] == winner["witness"]
            and extra["score"] == int(row["score"]),
            "unpaid winner",
        )
    elif not ordinary:
        extra = charges[-1]
        require(extra["step"] == "terminal", "cheap trigger owner missing")
    proof = extra if extra and int(extra["lower"]) > ordinary_owner else old
    lower = int(proof["lower"])
    retained, sha = credential(
        Path(proof["proof"]), spec["alignment"], spec["reference"]
    )
    bill = int(extra["work"]) if extra else 0
    require(
        0 < retained == lower <= int(row["score"]) and base + bill <= CAP,
        "invalid interval",
    )
    return {
        "case": c,
        "trigger": int(not ordinary),
        "eligible": int(eligible),
        "score": winner["score"],
        "witness": winner["witness"],
        "owner_before": ordinary_owner,
        "lower": lower,
        "owner": proof["proof"],
        "sha": sha,
        "old_lower": row["lower"],
        "old_used": row["used"],
        "base": base,
        "extra_work": bill,
        "used": base + bill,
        "new_floor": int(extra["lower"]) if extra else 0,
        "attempt": extra["folder"] if extra else "",
        "solve_cpu": float(extra["solve_cpu"]) if extra else 0,
        "replay_cpu": float(extra["check_cpu"]) if extra else 0,
    }


def run(d, cpus, check):
    source = d / "panel/control"
    root = d / "panel/finish"
    root.mkdir(exist_ok=True)
    inputs = [source / "matched.json", source / "summary.json", source / "audit.json"]
    for path in inputs:
        pin(path)
    seal(
        root / "lock.json",
        [Path(__file__), Path(__file__).with_name("repairs_panel_final.py"), *inputs],
        check,
    )
    specs = {r["case"]: r for r in read_rows(d / "panel/roster.tsv")}
    full = {
        r["case"]: r for r in read_rows(source / "results.tsv") if r["method"] == "full"
    }
    calls = {r["folder"]: r for r in read_rows(source / "calls.tsv")}
    charges = defaultdict(list)
    for b in read_rows(source / "usages.tsv"):
        if b["method"] == "full":
            charges[b["case"]].append(calls[b["folder"]])
    outcomes = workers(
        CASES,
        cpus,
        lambda c, cpu: purchase(d, root, full[c], charges[c], specs[c], cpu, check),
    )
    path = root / "results.tsv"
    table(path, outcomes, check=check or path.exists())
    print(digest(path))
    for k in (
        "trigger",
        "eligible",
        "score",
        "lower",
        "old_lower",
        "used",
        "old_used",
        "extra_work",
    ):
        print(k, sum(int(r[k]) for r in outcomes))
    seal(
        root / "summary.json",
        [
            root / "lock.json",
            path,
            *(Path(r["attempt"]) / "check.stdout" for r in outcomes if r["eligible"]),
        ],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpus", default="0,1")
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
