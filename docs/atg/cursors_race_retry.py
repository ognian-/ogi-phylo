"""Supplementary hard-budget continuation of guarded routes retaining a verified proof."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_native import MINIMUM, native
from cursors_panel_plan import LIVE_CAP
from cursors_race_grade import interval
from cursors_race_model import CASES, METHODS
from directed_oracle import native as load_graph
from directed_oracle import parse_tree
from frontier_actions import digest, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def remaining(row):
    """Only override a predicted shortfall after entry, never a partial or hard stop."""
    reason = row["stop"].split("/")
    if not (
        len(reason) == 3
        and reason[0] == "guard"
        and reason[2] in ("step2", "tail4")
        and int(row["room"]) >= MINIMUM
        and not int(row["defer"])
        and int(row["lower"]) > 0
    ):
        return []
    calendar = [
        (arm, step)
        for step in ("step2", "tail4")
        for arm in row["continuation"].split(",")
    ]
    return calendar[calendar.index(tuple(reason[1:])) :]


def extend(w, root, c, spec, rows, paid, check):
    cache = {}
    graph = load_graph(Path(spec["source"]))
    basis = graph.reference, parse_tree(graph, literal=True)[0]

    def buy(arm, step, prev, room, defer):
        k = arm, step, prev["commit"], room, defer
        if k not in cache:
            path = root / c / f"{len(cache):03d}-{arm}-{step}"
            owner = {**prev, "score": int(prev["score"])}
            call = native(
                w, path, spec, basis, arm, step, owner, room, defer, {}, 4, check
            )
            require(
                call["work"] <= room and call["start"] == owner["score"],
                "budget or snapshot mismatch",
            )
            cache[k] = call
        return cache[k]

    receipts = []
    for m in METHODS:
        r = rows[c, m]
        prior = paid[c, m]
        require(
            sum(int(x["work"]) for x in prior) + int(r["fee"]) == int(r["used"]),
            "paid ledger mismatch",
        )
        todo = remaining(r)
        for tag in ("control", "clamp", "defer"):
            best, proof = int(r["score"]), int(r["lower"])
            witness, evidence = r["witness"], r["proof"]
            used = int(r["used"])
            seen = {x["arm"]: x for x in prior}
            added = []
            for arm, step in todo if tag != "control" else ():
                room = LIVE_CAP - used
                if room < MINIMUM:
                    break
                prev = seen[arm]
                require(
                    prev["step"] == ("step0" if step == "step2" else "step2"),
                    "mistimed restart",
                )
                x = buy(arm, step, prev, room, tag == "defer")
                used += x["work"]
                added.append(x)
                seen[arm] = x
                if x["score"] < best:
                    best, witness = x["score"], x["witness"]
                if x["lower"] > proof:
                    proof, evidence = x["lower"], x["proof"]
                if not x["complete"]:
                    break
            require(
                used <= LIVE_CAP
                and proof <= best
                and Path(witness).is_file()
                and (not proof or Path(evidence).is_file()),
                "missing owner or overrun",
            )
            receipts.append(
                {
                    "case": c,
                    "method": m,
                    "rule": tag,
                    "eligible": int(bool(todo)),
                    "calls": len(added),
                    "complete": sum(x["complete"] for x in added),
                    "score": best,
                    "gain": int(r["score"]) - best,
                    "lower": proof,
                    "delta": proof - int(r["lower"]),
                    "used": used,
                    "extra": used - int(r["used"]),
                    "jobs": sum(x["jobs"] for x in added),
                    "verify": sum(x["verify_work"] for x in added),
                    "witness": witness,
                    "proof": evidence,
                    "callsites": ",".join(x["folder"] for x in added),
                }
            )
    return list(cache.values()), receipts


def run(w, check):
    root, live = w / "race/intervene", w / "panel/live"
    pin(live / "summary.json")
    pin(live / "lock.json")
    files = [
        root / "plan.json",
        Path(__file__),
        Path(__file__).with_name("cursors_panel_native.py"),
        live / "summary.json",
        live / "lock.json",
        w / "panel/roster.tsv",
        w / "release/budget/bin/larch3",
    ]
    seal(root / "lock.json", files, check or (root / "lock.json").exists())
    rows = {(r["case"], r["method"]): r for r in read_rows(live / "results.tsv")}
    calls = {r["folder"]: r for r in read_rows(live / "calls.tsv")}
    paid = defaultdict(list)
    for r in read_rows(live / "usages.tsv"):
        paid[r["case"], r["method"]].append(calls[r["folder"]])
    all_calls, receipts = [], []
    for spec in read_rows(w / "panel/roster.tsv"):
        c = spec["case"]
        new, settled = extend(w, root, c, spec, rows, paid, check)
        if new:
            print("actual interventions", c, len(new), flush=True)
        all_calls.extend(new)
        receipts.extend(settled)
    groups = defaultdict(list)
    for r in receipts:
        groups[r["method"], r["rule"]].append(r)
    totals = []
    for (m, rule), batch in groups.items():
        require(tuple(r["case"] for r in batch) == tuple(CASES), "case mismatch")
        totals.append(
            {
                "method": m,
                "rule": rule,
                **{
                    f: sum(r[f] for r in batch)
                    for f in (
                        "eligible",
                        "score",
                        "lower",
                        "delta",
                        "calls",
                        "complete",
                        "used",
                        "extra",
                        "jobs",
                        "verify",
                    )
                },
                "owners": sum(r["lower"] > 0 for r in batch),
                "max": max(r["used"] for r in batch),
                **interval([r["gain"] for r in batch]),
            }
        )
    outputs = []
    for name, batch in (
        ("calls", all_calls),
        ("receipts", receipts),
        ("totals", totals),
    ):
        if not batch:
            continue
        path = root / f"{name}.tsv"
        table(path, batch, check=check or path.exists())
        outputs.append(path)
    for r in all_calls:
        f = Path(r["folder"])
        require(digest(f / "check.stdout") == r["receipt"], "external audit changed")
        outputs.extend([f / "check.stdout", f / "run/LEDGER.jsonl", Path(r["witness"])])
        if r["proof"]:
            outputs.append(Path(r["proof"]))
    seal(
        root / "summary.json",
        [root / "lock.json", *outputs],
        check or (root / "summary.json").exists(),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    start = time.monotonic()
    while args.watch and not (args.w / "panel/live/summary.json").exists():
        require(time.monotonic() - start < 1800, "summary timeout")
        time.sleep(2)
    run(args.w.resolve(), args.check)
