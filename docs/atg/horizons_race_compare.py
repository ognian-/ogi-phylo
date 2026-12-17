"""Exploratory paired CPU comparison on the same prefixes as the cold import sample."""

import argparse
from pathlib import Path
from time import process_time_ns

from alternatives_rights import read_rows
from frontier_actions import require, table
from horizons_race_birth import spr
from horizons_race_cold import INDEX
from horizons_race_events import SEED, cohort, labels
from horizons_race_fast import price_function
from reversals_race_geometry import prefix
from stitches_rights import fee


def measured(h, v, order):
    case, period, group = v["case"], int(v["period"]), v["group"]
    start = process_time_ns()
    x = labels(SEED, case, group)
    _, paths, _, _, price = prefix(
        cohort(h, period) / "live" / group / case / "01", x, []
    )
    result = {
        "group": group,
        "case": case,
        "period": period,
        "prefix_ns": process_time_ns() - start,
    }
    for mode in ("fast", "explicit") if order % 2 else ("explicit", "fast"):
        tic = process_time_ns()
        if mode == "fast":
            scan = price_function(x)
            values = [list(scan(t[2])) for t in paths]
        else:
            values = [[price(b) for b in spr(t[2])] for t in paths]
        result[mode + "_ns"] = process_time_ns() - tic
        result[mode + "_work"] = fee(result["prefix_ns"] + result[mode + "_ns"])
        if mode == "fast":
            fast = values
        else:
            explicit = values
    require(fast == explicit, "graft mismatch")
    result["placements"] = sum(map(len, fast))
    for j in (0, 1):
        result[f"arm{j}"] = min(fast[j])
    return result


def compare(h, check):
    root = h / "race"
    path = root / "paired.tsv"
    data = read_rows(root / "spr.tsv")
    trials = [data[i] for i in INDEX]
    if not check and not path.exists():
        table(path, [measured(h, v, i) for i, v in enumerate(trials)])
    for a, b in zip(read_rows(path), trials, strict=True):
        require(
            all(a[k] == b[k] for k in ("arm0", "arm1", "group", "case", "period")),
            "bad sample",
        )
        for m in ("fast", "explicit"):
            require(
                int(a[m + "_work"]) == fee(int(a["prefix_ns"]) + int(a[m + "_ns"])),
                "mistimed",
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    compare(args.h.resolve(), args.check)
