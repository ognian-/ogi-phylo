"""Test the union of all nominated rows and reprice on alternate optima.

A feasible dual constrains this finite packing relaxation only. This experiment
cannot establish a new global record or an attainable score by itself.
"""

import argparse
import json
from fractions import Fraction as F
from math import ceil
from pathlib import Path

import adapt_face_bank as bank
from adapt_face_check import dual, verify_dual
from adapt_face_lp import Face
from adapt_separate import Native
from adapt_separate_points import informative, spread
from adapt_separate_trial import TURN, audit, controls
from flow_records import require, table
from response_records import encode


def feasible(ledger, rows, point, z, path):
    top, vector = dual(ledger, rows, point, z)
    verify_dual(ledger, rows, vector, top)
    require(top >= z, "inverted interval")
    path.write_bytes(encode({"total": str(top), "point": vector}))
    return top


def union(case, trial, out, binary, passes):
    path = out / case
    path.mkdir()
    x, rows, old = bank.load(case, path)
    goal = F(old["total"])
    pool = {}
    shapes = bank.PREVIOUS / "records-pool" / case / "shapes.json"
    bank.add(pool, json.loads(shapes.read_text()))
    for method, _ in controls([{}, {}, {}]):
        bank.add(pool, json.loads((trial / case / f"{method}.json").read_text()))
    native = Native(case, binary)
    sites = informative(case, x)
    base = Face(rows, goal - x.base)
    batches = []
    summary = []
    for step in range(passes + 1):
        value, point, _ = base.solve(pool)
        numeric = x.base + value
        bound = feasible(x, rows | pool, point, goal, path / f"dual{step}.json")
        print(case, step, len(pool), numeric, float(bound - goal), flush=True)
        record = {
            "case": case,
            "step": step,
            "q_rows": len(pool),
            "old": str(goal),
            "max_gap": str(bound - goal),
            "ceiling": ceil(bound),
            "new": 0,
        }
        summary.append(record)
        if step == passes or numeric > float(goal) + 1e-7:
            break
        model = Face(rows | pool, goal - x.base)
        v = spread(model, sites)
        paid = {i: a for i, a in zip(model.ids, v, strict=True) if a > 1e-10}
        proposals = native.separate(paid, TURN + step + 1)
        batches.append(proposals)
        before = len(pool)
        bank.add(pool, proposals)
        record["new"] = len(pool) - before
        (path / f"spread{step}.json").write_bytes(
            encode(
                {
                    "prices": [
                        [i, float(a)] for i, a in paid.items() if isinstance(i, int)
                    ],
                    "stats": native.stats,
                    "proposals": proposals,
                }
            )
        )
        if not record["new"]:
            break
    stats = audit(native.source, batches)
    require(
        sum(s[1] for s in stats) == sum(map(len, batches)), "checked repricing rows"
    )
    (path / "checked.json").write_bytes(encode(stats))
    return summary


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("trial", type=Path)
    cli.add_argument("runner", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--passes", type=int, default=4)
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    data = [
        s
        for name in bank.CASES
        for s in union(name, args.trial, args.out, args.runner, args.passes)
    ]
    table(args.out / "summary.tsv", data)
