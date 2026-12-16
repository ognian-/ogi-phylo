"""Generate the shared offer list by exhaustive rooted NNI scans."""

import argparse
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from frontier_actions import require, table, write
from reach_temporal import enumerate_case
from survive_predict import read_rows


def acquire(m, check):
    rows = read_rows(m / "policy/roster.tsv")
    require(len(rows) == 64 and all(r["seed"] == "7719318" for r in rows), "roster")
    d = m / "temporal/fresh"
    if not check:
        d.mkdir()
    t = time.monotonic_ns()
    with ProcessPoolExecutor(2) as pool:
        results = list(pool.map(enumerate_case, [(row, d, check) for row in rows]))
    cases, parents, arcs, replies, compute, delivery = zip(*results, strict=True)
    table(d / "cases.tsv", cases, check)
    for k, data in [("arcs", arcs), ("replies", replies), ("parents", parents)]:
        flat = [x for block in data for x in block]
        table(d / f"{k}.tsv", flat, check)
        print(k, len(flat))
    if not check:
        write(
            d / "cost.json",
            {
                "compute_ns": sum(compute),
                "delivery_ns": sum(delivery),
                "wall_ns": time.monotonic_ns() - t,
            },
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("m", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    acquire(a.m.resolve(), a.check)
