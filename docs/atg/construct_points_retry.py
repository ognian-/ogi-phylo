"""Retry unresolved integer ceilings after exact packing restrictions and grouping."""

import argparse
import json
import warnings
from collections import defaultdict
from fractions import Fraction
from pathlib import Path
from time import monotonic

import numpy as np
from scipy.optimize import Bounds, LinearConstraint, milp
from scipy.sparse import coo_matrix

import construct_points as c
import construct_points_check as checker
from flow_records import require


def reduce(rows, base, lower, masses):
    """Use nonnegative cost terms to tighten every variable and paid slack."""
    selected = {k: (*rows[k], v) for k, v in masses.items()}
    z, prices, slacks, _, _ = c.pack.hybrid.exact(base, selected)
    room = lower - z
    require(room >= 0, "target below the exact packing")
    upper = {k: room // p for k, (_, p) in zip(masses, slacks, strict=True)}
    bank = c.scaled(rows)
    columns = defaultdict(list)
    for r, (a, _) in enumerate(bank.values()):
        for i, v in a.items():
            columns[i].append((r, v))
    by_signature = {}
    for i, v in columns.items():
        if prices.get(i, int(type(i) is int)) > room:
            continue
        if not any(w > 0 for _, w in v):
            continue
        by_signature.setdefault((type(i), tuple(v)), i)
    keys = list(by_signature.values())
    entries, ceiling, labels = [], [], []
    for j, i in enumerate(keys):
        p = prices.get(i, 0)
        site = int(type(i) is int)
        labels.append(site)
        ceiling.append(room // p if p else np.inf)
        entries.extend((r, j, v) for r, v in columns[i])
    r, j, val = zip(*entries, strict=True)
    a = coo_matrix((val, (r, j)), shape=(len(rows), len(keys))).tocsc()
    rhs = [b for _, b in bank.values()]
    caps = [b + upper.get(k, np.inf) for k, (_, b) in bank.items()]
    goal = lower - base
    constraints = [LinearConstraint(a, rhs, caps), LinearConstraint(labels, goal, goal)]
    return keys, constraints, Bounds(0, ceiling), bank


def solve(rows, base, lower, masses, seconds):
    keys, constraints, bounds, bank = reduce(rows, base, lower, masses)
    t = monotonic()
    with warnings.catch_warnings():
        warnings.filterwarnings(
            "ignore", message="Unrecognized options detected.*", category=RuntimeWarning
        )
        result = milp(
            [0] * len(keys),
            integrality=1,
            constraints=constraints,
            bounds=bounds,
            options={"time_limit": seconds, "threads": 1},
        )
    status = {1: "timeout", 2: "numerical-infeasible"}.get(result.status, "solver-miss")
    panel = []
    if result.x is not None:
        p = {i: round(x) for i, x in zip(keys, result.x, strict=True) if x > 0.5}
        c.check(bank, lower - base, p)
        status = "checked"
        for q in c.points.orbit(bank, p, 716261, 16):
            if all(c.key(prev) != c.key(q) for prev in panel):
                panel.append(q)
            if len(panel) == 8:
                break
    return {
        "columns": len(keys),
        "status": status,
        "elapsed": monotonic() - t,
        "points": [list(p.items()) for p in panel],
    }


def retry(args, name):
    folder = args.source / name
    _, base, lower, rows, _, _ = c.restore(name)
    obs, ref = checker.observations(name)
    cache = {}
    paths = sorted(folder.glob("round-*.json"), key=lambda p: int(p.stem.split("-")[1]))
    for path in paths:
        entry = json.loads(path.read_bytes())
        checker.add(rows, entry["delta"], obs, ref, cache)
    require(not entry["points"], "already resolved")
    masses = {
        checker.unkey(k, i): Fraction(n, d) for k, i, n, d in entry["joint"]["terms"]
    }
    out = args.out / (name + ".json")
    if args.check:
        result = json.loads(out.read_bytes())
    else:
        result = solve(rows, base, lower, masses, args.seconds)
        with out.open("xb") as file:
            file.write(c.pack.encode(result))
    panel = checker.check_panel(
        c.scaled(rows), lower - base, checker.canonical(result["points"])
    )
    require((result["status"] == "checked") == bool(panel), "wrong status")
    print(
        name,
        len(rows),
        result["columns"],
        result["status"],
        len(panel),
        result["elapsed"],
        flush=True,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--cases", nargs="+", choices=c.CASES, default=c.CASES)
    parser.add_argument("--seconds", type=int, default=10)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    for name in args.cases:
        retry(args, name)


if __name__ == "__main__":
    main()
