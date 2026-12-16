"""Generate and seal every eligible parent before the independent draw."""

import argparse
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import require, table, write
from reach_temporal import enumerate_case
from survive_predict import read_rows


def acquire(u, check):
    rows = read_rows(u / "policy/roster.tsv")
    require(len(rows) == 64 and all(r["seed"] == "7719319" for r in rows), "roster")
    d = u / "temporal/fresh"
    if not check:
        d.mkdir()
    with ProcessPoolExecutor(2) as pool:
        t = time.monotonic_ns()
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
    paths = [
        *sorted(d.glob("*.tsv")),
        d / "cost.json",
        u / "policy/roster.tsv",
        u / "panel/start.json",
        u / "temporal/plan.json",
    ]
    for code in (
        "active_temporal_menu",
        "active_temporal_prefix",
        "reach_temporal",
        "memory_temporal_menu",
        "phase_tie_repair",
        "frontier_trials",
        "construct_spectral_graph",
    ):
        paths.append(Path(__file__).with_name(code + ".py").resolve())
    seal(d.parent / "menu.json", paths, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("u", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    acquire(a.u.resolve(), a.check)
