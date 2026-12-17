"""Sensitivity to starting menu preparation only when the first donor is requested."""

import argparse
from collections import defaultdict
from pathlib import Path

from bundles_panel_grade import order
from construct_panel_donors import seal
from frontier_actions import require, table
from preserve_panel_starts import CAPS, OLD_ORDER
from reach_panel_runs import pin
from response_schedule_lock import tariff
from survive_predict import read_rows


def run(q, check):
    root = q / "panel"
    pin(root / "grade.json")
    states = defaultdict(list)
    for r in read_rows(root / "checkpoints.tsv"):
        states[r["case"], r["arm"], r["segment"]].append(r)
    fees = {
        r["case"]: tariff(int(r["process_ns"]))
        for r in read_rows(q / "paired/cost.tsv")
    }
    results = {(r["case"], r["method"]): r for r in read_rows(root / "results.tsv")}
    out = []
    for c, fee in fees.items():
        new = results[c, "price"]
        old = results[c, "price-previous"]
        require(
            tuple(old["prefix"].split(",")) == OLD_ORDER
            and new["continuation"] == old["continuation"],
            "wrong order",
        )
        for cap in CAPS:
            limit = cap * 1_000_000
            upfront = deferred = int(old["start"])
            work = int(old["bootstrap_work"])
            paid = False
            for segment, arm in order(OLD_ORDER, old["continuation"].split(",")):
                paid |= arm != "none"
                for record in states[c, arm, segment]:
                    price = int(record["price"])
                    total = work + int(record["work"])
                    if total + fee <= limit:
                        upfront = min(upfront, price)
                    if total + (fee if paid else 0) <= limit:
                        deferred = min(deferred, price)
                work += int(states[c, arm, segment][-1]["work"])
            require(
                work == int(old["work"])
                and deferred <= upfront == int(old[f"planned{cap}"]),
                "upfront reconstruction",
            )
            current = int(new[f"planned{cap}"])
            out.append(
                {
                    "case": c,
                    "cap": cap,
                    "tariff": fee,
                    "upfront": upfront,
                    "deferred": deferred,
                    "shared_first": current,
                    "saved_deferring": upfront - deferred,
                    "advantage_shared": deferred - current,
                }
            )
    path = root / "delay.tsv"
    table(path, out, check=check or path.exists())
    for cap in CAPS:
        print(
            cap,
            *[
                sum(r[k] for r in out if r["cap"] == cap)
                for k in (
                    "upfront",
                    "deferred",
                    "shared_first",
                    "saved_deferring",
                    "advantage_shared",
                )
            ],
        )
    seal(root / "delay.json", [root / "grade.json", path, Path(__file__)], check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
