"""Secondary audit of legal structural replies on all independently sampled restarts."""

import argparse
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
from construct_spectral_graph import Landscape
from frontier_actions import digest, require, table
from memory_temporal import CLOCKS
from memory_temporal_trace import uptake
from survive_predict import read_rows


def trace(u, check):
    d = u / "temporal"
    selected = [(r["case"], r["parent"]) for r in read_rows(u / "panel/sample.tsv")]
    first = defaultdict(set)
    second = defaultdict(set)
    for r in read_rows(d / "fresh/arcs.tsv"):
        first[r["case"], r["parent"]].add(int(r["split"]))
    for r in read_rows(d / "fresh/replies.tsv"):
        second[r["case"], r["parent"]].add((int(r["split"]), int(r["reply_split"])))
    jobs, stages = [], []
    last = None
    for c, p in selected:
        k = c, p
        if c != last:
            g = Landscape(ft.data(f"literal-7719319/{c}"))
            last = c
        paths = {s: u / "panel/branches" / c / p / s / "run" for s in CLOCKS}
        require(
            len({digest(r / "grammar-000002/witness.pb") for r in paths.values()}) == 1,
            "starting witness",
        )
        for clock, run in paths.items():
            a, b = uptake(run, k, clock, g, first[k], second[k])
            jobs.extend(a)
            stages.extend(b)
    require(len(jobs) == 4000 and len(stages) == 2000, "paid traces")
    for name, rows in [("offers", jobs), ("retention", stages)]:
        table(d / f"{name}.tsv", rows, check)
    for label in ("first", "reply", "conditioned", "strict", "reply_only"):
        end = [r for r in stages if r["jobs"] == 8]
        print(
            label,
            *(sum(r[prefix + label] for r in end) for prefix in ("all_", "seen_", "")),
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("u", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    trace(args.u.resolve(), args.check)
