"""Exploratory permutations with identical acquisitions, survivors and continuations."""

import argparse
from collections import defaultdict
from itertools import permutations
from pathlib import Path

from alternatives_panel_pay import assemble, settle
from alternatives_panel_plan import ARMS, CAPS
from construct_panel_donors import seal
from frontier_actions import require, table
from preserve_panel_grade import intake
from reach_panel_runs import pin
from survive_predict import read_rows


def inputs(root):
    grouped = defaultdict(list)
    for r in read_rows(root / "checkpoints.tsv"):
        grouped[r["case"], r["arm"], r["segment"]].append(r)
    return {
        (r["case"], r["arm"], r["segment"]): (
            r,
            grouped[r["case"], r["arm"], r["segment"]],
        )
        for r in read_rows(root / "segments.tsv")
    }


def parts(spec):
    costs = intake(spec)
    require(costs.pop("construct_work") == 0, "unexpected construction fee")
    return costs


def run(q, check):
    root = q / "panel"
    pin(root / "grade.json")
    lookup = inputs(root)
    choices = {
        (r["case"], r["cap"]): r
        for r in read_rows(root / "schedules.tsv")
        if r["method"] == "price"
    }
    menu = {r["case"]: int(r["process_ns"]) for r in read_rows(q / "paired/cost.tsv")}
    results = []
    for spec in read_rows(root / "roster.tsv"):
        c = spec["case"]
        start = int(spec["admission"])
        initial = parts(spec)
        suffix = tuple(choices[c, "256"]["continuation"].split(","))
        for order in permutations(ARMS):
            calls, bill = assemble(spec, lookup, menu[c], 0, order, suffix, initial)
            for cap in CAPS:
                original = choices[c, str(cap)]
                require(
                    int(original["work"]) == bill["work"]
                    and tuple(original["continuation"].split(",")) == suffix,
                    "timing-dependent rule",
                )
                limit = cap * 1_000_000
                soft = settle(calls, start, limit)
                hard = settle(calls, start, limit, hard=True)
                planned = settle(calls, start, limit, "planned")
                if order == ARMS:
                    require(
                        soft["score"] == int(original[f"score{cap}"])
                        and soft["overrun"] == int(original[f"overrun{cap}"])
                        and str(soft["lower"]) == original[f"score{cap}_lower"]
                        and hard["score"] == int(original[f"hard{cap}"]),
                        "registered order",
                    )
                results.append(
                    {
                        "case": c,
                        "order": ",".join(order),
                        "cap": cap,
                        **{
                            k: soft[k]
                            for k in (
                                "score",
                                "jobs",
                                "used",
                                "overrun",
                                "lower",
                                "proof",
                            )
                        },
                        "hard": hard["score"],
                        "planned": planned["score"],
                        "complete": int(soft["jobs"] >= 6),
                        "owned": int(bool(soft["lower"])),
                        "gain": int(soft["lower"] or 0) - int(spec["floor"])
                        if spec["floor"]
                        else 0,
                    }
                )
    totals = []
    for order in permutations(ARMS):
        for cap in CAPS:
            sub = [
                r for r in results if r["cap"] == cap and r["order"] == ",".join(order)
            ]
            totals.append(
                {
                    "order": ",".join(order),
                    "cap": cap,
                    **{
                        k: sum(r[k] for r in sub)
                        for k in (
                            "score",
                            "hard",
                            "planned",
                            "owned",
                            "gain",
                            "complete",
                            "used",
                            "overrun",
                        )
                    },
                }
            )
    files = [root / "grade.json", Path(__file__)]
    for name, rows in (("order", results), ("order-totals", totals)):
        path = root / (name + ".tsv")
        table(path, rows, check=check or path.exists())
        files.append(path)
    seal(root / "order.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
