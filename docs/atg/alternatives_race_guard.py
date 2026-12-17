"""Independent prefix accounting and exploratory one-call admission guards."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

from alternatives_race_grade import interval, validate
from alternatives_race_model import CAPS, CASES, CLOCKS, METHODS
from frontier_actions import require, table
from preserve_race_model import calendar
from preserve_race_validate import initial
from survive_predict import read_rows


def records(v):
    grouped = defaultdict(list)
    for x in read_rows(v / "panel/checkpoints.tsv"):
        folder = Path(x["folder"]) / "run"
        grouped[x["case"], x["arm"], x["segment"]].append(
            {
                "price": int(x["price"]),
                "jobs": int(x["jobs"]),
                "work": int(x["work"]),
                "lower": int(x["lower"] or 0),
                "proof": str(folder / x["evidence"] / "proof.txt")
                if x["evidence"]
                else "",
                "witness": str(folder / x["snapshot"] / "witness.pb"),
            }
        )
    specs = {}
    for s in read_rows(v / "panel/roster.tsv"):
        specs[s["case"]] = s
        floor, file = initial(s["snapshot"])
        require(floor == int(s["floor"] or 0), "wrong initial proof")
        grouped[s["case"], "initial", "initial"].append(
            {
                "price": int(s["admission"]),
                "jobs": 0,
                "work": int(s["work"]),
                "lower": floor,
                "proof": file,
                "witness": str(Path(s["snapshot"]) / "witness.pb"),
            }
        )
    return grouped, specs


def execute(records, expenses, plan, start, cap, guard):
    c = plan["case"]
    limit = cap * 10**6
    openings = [("step0", a) for a in plan["prefix"].split(",")]
    route = [
        ("initial", "initial"),
        *openings,
        *calendar(plan["incumbent"], plan["parent"]),
    ]
    used = paid = launched = jobs = owned = calls = 0
    score = start
    proof = ""
    witness = "source"
    stopped = ""
    last = ""
    for segment, a in route:
        # Only the retrospective bound may inspect the price of an unpurchased invocation.
        if used >= limit:
            break
        if segment in ("step2", "tail4") and guard in CLOCKS:
            field = guard + ("_first" if segment == "step2" else "_tail")
            estimate = int(expenses[c, a][field])
            if used + estimate > limit:
                stopped = segment
                break
        checkpoints = records[c, a, segment]
        end = checkpoints[-1]
        if guard == "hard" and used + end["work"] > limit:
            stopped = segment
            break
        for r in checkpoints:
            if used + r["work"] > limit:
                break
            paid = used + r["work"]
            jobs = launched + r["jobs"]
            if witness == "source" or r["price"] < score:
                score, witness = r["price"], r["witness"]
            if r["lower"] > owned:
                owned, proof = r["lower"], r["proof"]
        used += end["work"]
        last = segment
        launched += end["jobs"]
        calls += 1
    overrun = max(0, used - limit)
    require(
        owned <= score <= start
        and paid <= min(used, limit)
        and jobs <= launched
        and (guard != "hard" or not overrun),
        "bad settlement",
    )
    return {
        "score": score,
        "lower": owned,
        "paid": paid,
        "jobs": jobs,
        "used": used,
        "launched": launched,
        "calls": calls,
        "witness": witness,
        "proof": proof,
        "overrun": overrun,
        "stopped": stopped,
        "final": last,
    }


def reconcile(output, source, cap, guard):
    hard = guard == "hard"
    for field in (
        "score",
        "jobs",
        "paid",
        "lower",
        "witness",
        "proof",
        "used",
        "overrun",
        "launched",
        "calls",
    ):
        if field in ("score", "paid", "lower", "jobs"):
            k = (
                ("hard" if hard else "score")
                + str(cap)
                + ("_" + field if field != "score" else "")
            )
        else:
            k = ("hard_" if hard else "") + field + str(cap)
        actual = source[k] if field in ("witness", "proof") else int(source[k] or 0)
        require(
            output[field] == actual,
            (
                "changed endpoint",
                source["case"],
                source["method"],
                cap,
                field,
                output[field],
                actual,
            ),
        )


def process(v):
    validate(v)
    events, specs = records(v)
    costs = {(r["case"], r["arm"]): r for r in read_rows(v / "race/expenses.tsv")}
    plans = {
        (r["case"], r["method"], int(r["cap"])): r
        for r in read_rows(v / "race/decisions.tsv")
    }
    schedules = {
        (r["case"], r["method"], int(r["cap"])): r
        for r in read_rows(v / "panel/schedules.tsv")
    }
    require(
        set(schedules) == set(plans)
        and len(plans) == len(CASES) * len(METHODS) * len(CAPS),
        "schedule coverage",
    )
    receipts = []
    batches = defaultdict(list)
    for (c, m, k), q in plans.items():
        for guard in ("soft", "hard", *CLOCKS):
            d = execute(events, costs, q, int(specs[c]["admission"]), k, guard)
            if guard in ("soft", "hard"):
                reconcile(d, schedules[c, m, k], k, guard)
            record = {"case": c, "method": m, "cap": k, "gate": guard, **d}
            receipts.append(record)
            batches[m, k, guard].append(record)
    totals = []
    for (m, k, guard), group in batches.items():
        baseline = batches[m, k, "soft"]
        brief = {
            field: sum(r[field] for r in group)
            for field in ("score", "used", "paid", "launched", "jobs", "overrun")
        }
        brief.update(
            {
                "owners": sum(r["lower"] > 0 for r in group),
                "lower_losses": sum(
                    x["lower"] < y["lower"]
                    for x, y in zip(group, baseline, strict=True)
                ),
                "lost_proof_points": sum(
                    y["lower"] - x["lower"]
                    for x, y in zip(group, baseline, strict=True)
                    if x["lower"] and y["lower"]
                ),
                "stopped": sum(bool(r["stopped"]) for r in group),
                "overruns": sum(bool(r["overrun"]) for r in group),
                "suffix_overruns": sum(
                    bool(r["overrun"]) and r["final"] in ("step2", "tail4")
                    for r in group
                ),
            }
        )
        changes = [
            x["score"] - y["score"] for x, y in zip(group, baseline, strict=True)
        ]
        require(all(x >= 0 for x in changes), "non-prefix action")
        value = interval(changes)
        totals.append(
            {
                "method": m,
                "cap": k,
                "gate": guard,
                **brief,
                "points_lost": value["delta"],
                "cases_worse": value["wins"],
                "lo": value["lo"],
                "hi": value["hi"],
            }
        )
    return {"guard_events": receipts, "guards": totals}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("v", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    v = args.v.resolve()
    start = time.monotonic()
    while args.watch and not (v / "panel/grade.json").exists():
        require(time.monotonic() - start < 1800, "missing schedules")
        time.sleep(2)
    for key, batch in process(v).items():
        path = v / "race" / f"{key}.tsv"
        table(path, batch, check=args.check or path.exists())
        print(key, len(batch), flush=True)
