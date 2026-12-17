"""Price every rooted SPR using rerooted packed Fitch messages on each pruned tree."""

import argparse
from functools import cache
from pathlib import Path
from resource import RUSAGE_SELF, getrusage
from time import process_time_ns

from alternatives_rights import read_rows
from frontier_actions import require, table
from horizons_race_birth import cut
from horizons_race_events import SEED, cohort, labels
from reversals_race_geometry import prefix
from stitches_rights import fee


def price_function(x):
    full = (1 << len(x["reference"])) - 1

    def mask(s):
        return tuple(sum(1 << j for j, c in enumerate(s) if c == a) for a in "ACGT") + (
            0,
        )

    ext = mask(x["reference"])
    leaf = {p: mask(s) for p, s in x["leaves"].items()}

    def join(u, v):
        a, b, c, d, e = u
        i, j, k, m, n = v
        r, s, t, w = a & i, b & j, c & k, d & m
        f = full ^ (r | s | t | w)
        return (
            r | ((a | i) & f),
            s | ((b | j) & f),
            t | ((c | k) & f),
            w | ((d | m) & f),
            e + n + f.bit_count(),
        )

    @cache
    def down(t):
        return leaf[t] if isinstance(t, str) else join(down(t[0]), down(t[1]))

    def graft(t, detached, up):
        # The upward message contains the fixed reference and every tip outside t.
        yield join(join(down(t), detached), up)[4]
        if not isinstance(t, str):
            left, right = t
            yield from graft(left, detached, join(up, down(right)))
            yield from graft(right, detached, join(up, down(left)))

    def all_prices(t):
        for p, r in cut(t):
            yield from graft(r, down(p), ext)

    return all_prices


def run(h, check):
    root = h / "race"
    path = root / "messages.tsv"
    spr = read_rows(root / "spr.tsv")
    if not check and not path.exists():
        rows = []
        for r in spr:
            group, case, period = r["group"], r["case"], int(r["period"])
            folder = cohort(h, period) / "live" / group / case / "01"
            tic = process_time_ns()
            x = labels(SEED, case, group)
            _, paths, _, _, _ = prefix(folder, x, [])
            prep = process_time_ns()
            f = price_function(x)
            values = [min(f(t[2])) for t in paths]
            end = process_time_ns()
            rows.append(
                {
                    "group": group,
                    "case": case,
                    "period": period,
                    "arm0": values[0],
                    "arm1": values[1],
                    "prefix_ns": prep - tic,
                    "spr_ns": end - prep,
                    "charge": fee(end - tic),
                    "peak_kib": getrusage(RUSAGE_SELF).ru_maxrss,
                }
            )
            if len(rows) % 20 == 0:
                print(len(rows), rows[-1]["charge"], flush=True)
        table(path, rows)
    for r, s in zip(read_rows(path), spr, strict=True):
        require(
            all(r[k] == s[k] for k in ("group", "case", "period", "arm0", "arm1")),
            "SPR message price drift",
        )
        require(
            fee(int(r["prefix_ns"]) + int(r["spr_ns"])) == int(r["charge"]),
            "wrong tariff",
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.h.resolve(), args.check)
