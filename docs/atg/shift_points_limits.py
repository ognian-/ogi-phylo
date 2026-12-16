"""Look for integer assignments at the record endpoints of two other pools."""

import argparse
import json
from pathlib import Path
from time import monotonic

import numpy as np
import shift_points as study
import shift_points_learn as search
from flow_records import require

TARGETS = {"d3": 7935, "d4": 11043}


def extend(rows, name):
    obs, ref = study.checker.observations(name)
    cache = {}
    for path in sorted((study.HISTORY / "points/run" / name).glob("round-*.json")):
        for k, j in json.loads(path.read_bytes())["delta"]:
            if k == "q":
                key = study.checker.unkey(k, j)
                if key not in rows:
                    rows[key] = study.checker.price(key, obs, ref, cache)


def run(args, name):
    t = monotonic()
    bank = search.load(study.source(name))
    rows = study.pool(name)
    original = len(rows)
    folder = args.out / name
    path = folder / "stop.txt"
    target = TARGETS[name]
    if not args.check:
        if args.extend:
            extend(rows, name)
        full = search.matrices(bank, rows)
        reps, maxima, cons = search.reduced(full, 0, target - full.base)
        print(name, len(full.rhs), len(reps), monotonic() - t, flush=True)
        p, stats = search.solve(
            full, 0, target, reps, maxima, cons, set(), args.seconds, 0
        )
        print(name, stats, monotonic() - t, flush=True)
        folder.mkdir(parents=True, exist_ok=True)
        if p is None:
            print(name, "unresolved", flush=True)
            return
        with path.open("xb") as file:
            file.write(search.wire(p[None, :]))
    point = study.banks.decode(path.read_bytes(), b"POINTS2")
    require(len(point) == 1 and bank.verify(point)[0] == target, "original bank")
    require(np.all(study.evaluate(rows, point) >= 0), "failed projection")
    print(name, len(bank.rhs), original, "checked", target, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("--cases", nargs="+", choices=TARGETS, default=list(TARGETS))
    cli.add_argument("--seconds", type=float, default=24)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--extend", action="store_true")
    args = cli.parse_args()
    for name in args.cases:
        run(args, name)
