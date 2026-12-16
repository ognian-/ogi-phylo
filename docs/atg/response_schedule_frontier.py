"""Descriptive cost sensitivities after opening every held branch.

These are prefix sums in a fixed order. They ignore an unfinished job and
the primary design's launch guard. Neither future charges nor these extra
scores feed back into the prospective scheduler.
"""

import argparse
from pathlib import Path

from frontier_actions import read, require, table
from response_schedule import PANELS
from response_schedule_grade import bill, contrast
from response_schedule_lock import ALL, CONTROLS, COST_RATE, read_rows, tariff

METHODS = ("cpu", "joint", "fixed")
LIMITS = (4, 6, 8, 10, 12, 16, 24)


def costs(entry):
    ns = sum(round(1e9 * float(entry[k])) for k in ("solve_cpu", "check_cpu"))
    require(ns > 0, "invalid CPU meter")
    return {
        "cpu": tariff(ns),
        "joint": bill(entry, "joint"),
        "fixed": int(entry["work"]) + COST_RATE,
    }


def frontier(plan, slate):
    rows = []
    charges = {a: costs(r) for a, r in slate.items()}
    for p in CONTROLS:
        for mode in METHODS:
            spent = tariff(plan["forecast_ns"][p])
            score = int(slate["hold"]["prefix"])
            count = 0
            arms = plan["queue"][p]
            for seconds in LIMITS:
                cap = seconds * COST_RATE
                while count < len(arms):
                    name = arms[count]
                    price = charges[name][mode]
                    if price + spent > cap:
                        break
                    count += 1
                    spent += price
                    score = min(score, int(slate[name]["score"]))
                rows.append(
                    {
                        "case": plan["case"],
                        "policy": p,
                        "cost": mode,
                        "seconds": seconds,
                        "score": score,
                        "charged": spent,
                        "n": count,
                    }
                )
    return rows


def totals(folder, plans, check):
    rows = read_rows(folder / "actions/held.tsv")
    archives = {(r["case"], r["candidate_id"]): r for r in rows}
    trace = []
    cases = sorted({case for case, _ in archives})
    require(len(rows) == len(archives) == 12 * len(cases), "incomplete slate")
    for case in cases:
        trace.extend(frontier(plans[case], {a: archives[case, a] for a in ALL}))
    summary = []
    for mode in METHODS:
        for limit in LIMITS:
            by = {p: [] for p in CONTROLS}
            for r in trace:
                if r["cost"] == mode and r["seconds"] == limit:
                    by[r["policy"]].append(r)
            for p, items in by.items():
                summary.append(
                    {
                        "cost": mode,
                        "seconds": limit,
                        "policy": p,
                        "score": sum(v["score"] for v in items),
                        "charged": sum(v["charged"] for v in items),
                        "launches": sum(v["n"] for v in items),
                        "empty": sum(v["n"] == 0 for v in items),
                        **contrast(items, by["full"]),
                    }
                )
    table(folder / "frontier.tsv", summary, check=check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--panels", choices=PANELS, nargs="+", default=PANELS)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    base = args.archive.resolve() / "schedule"
    plans = {r["case"]: r for r in read(base / "forecast.json")}
    for p in args.panels:
        totals(base / p, plans, args.check)
