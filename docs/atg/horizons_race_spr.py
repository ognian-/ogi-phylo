"""Measure price-only SPR path selection separately from descriptive join inventory costs."""

import argparse
from pathlib import Path
from resource import RUSAGE_SELF, getrusage
from time import process_time_ns

from alternatives_rights import read_rows, verify_pins
from frontier_actions import require, table
from horizons_race_birth import spr
from horizons_race_events import SEED, cohort, labels
from reversals_race_geometry import prefix
from stitches_rights import fee


def quote(job):
    h, period, group, case = job
    start = process_time_ns()
    x = labels(SEED, case, group)
    _, paths, _, _, price = prefix(
        cohort(h, period) / "live" / group / case / "01", x, []
    )
    result = {"group": group, "case": case, "period": period}
    for arm, path in enumerate(paths):
        t = path[2]
        base = price(t)
        result["arm" + str(arm)] = min(
            base, min(price(neighbor) for neighbor in spr(t))
        )
    greedy = price(paths[0][6]) - price(paths[1][6])
    gap = price(paths[0][2]) - price(paths[1][2])
    result["first"] = int((result["arm0"] - result["arm1"] or greedy or gap) > 0)
    cost = process_time_ns() - start
    return {
        **result,
        "cost_ns": cost,
        "work": fee(cost),
        "peak_kib": getrusage(RUSAGE_SELF).ru_maxrss,
    }


def run(h, check):
    root = h / "race"
    verify_pins(root / "outcomes.json")
    catalog = {
        (q["group"], q["case"], int(q["arm"])): int(q["now"])
        for q in read_rows(root / "expanded.tsv")
    }
    path = root / "spr.tsv"
    if not check and not path.exists():
        values = []
        for v in read_rows(root / "votes.tsv"):
            row = quote((h, int(v["period"]), v["group"], v["case"]))
            values.append(row)
            if len(values) % 20 == 0:
                print(len(values), row["work"], flush=True)
        table(path, values)
    for row, v in zip(read_rows(path), read_rows(root / "votes.tsv"), strict=True):
        require(all(row[k] == v[k] for k in ("group", "case", "period")), "misplaced")
        for arm in (0, 1):
            require(
                int(row[f"arm{arm}"]) == catalog[row["group"], row["case"], arm],
                "SPR mismatch",
            )
        first = int(
            (int(row["arm0"]) - int(row["arm1"]) or int(v["greedy"]) or int(v["gap"]))
            > 0
        )
        require(
            first == int(row["first"]) and fee(int(row["cost_ns"])) == int(row["work"]),
            "bad quote",
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.h.resolve(), args.check)
