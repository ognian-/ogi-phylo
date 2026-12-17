"""Find rational primal and dual witnesses on Q1 and its 360-cut expansion."""

import argparse
import json
import time
from collections import defaultdict
from fractions import Fraction
from pathlib import Path

import numpy as np
from bundles_cap import add, setup, solve
from construct_records_pack import active as rows
from foundry_face import digest, require
from hybrid_search import rational_basis
from preserve_dual import get_bank, origin

GOAL = Fraction(1247, 2)
NEW = 378213


def basis(b, ids, y):
    vector = np.zeros(len(b.rhs))
    vector[ids] = y
    lines, m = rows(b, vector)
    prices = rational_basis(lines, m)
    require(prices is not None, "rational packing reconstruction")
    return [[int(i), str(w)] for i, w in sorted(prices.items())]


def dual(b, ids, terms):
    loads = defaultdict(Fraction)
    value = Fraction(b.base)
    paid = set()
    for i, w in terms:
        mass = Fraction(w)
        require(
            type(i) is int
            and 0 <= i < len(b.rhs)
            and i in ids
            and i not in paid
            and mass > 0,
            "unavailable term",
        )
        value += int(b.rhs[i]) * mass
        row = b.rows.getrow(i)
        for k, v in zip(row.indices, row.data, strict=True):
            loads[int(k)] += int(v) * mass
        paid.add(i)
    require(all(v <= int(k < b.sites) for k, v in loads.items()), "overload")
    return value


def scaled(b, x):
    d = 1
    import math

    for v in x[x > 1e-8]:
        d = math.lcm(d, Fraction(float(v)).limit_denominator(1000000).denominator)
        if d > 1e8:
            break
    require(d <= 1e8, "unresolved assignment")
    return d, np.rint(x * d).astype(np.int64)


def slack(b, d, y):
    require(type(d) is int and 0 < d <= 10**8 and y.dtype == np.int64, "denominator")
    require(
        int(abs(b.rows.data).max()) * int(np.diff(b.rows.indptr).max()) * int(y.max())
        + d * int(b.rhs.max())
        < 2**63,
        "integer range",
    )
    s = b.evaluate(y[None, :])[:, 0] - (d - 1) * b.rhs
    require(Fraction(int(y[: b.sites].sum()), d) + b.base == GOAL, "wrong objective")
    return s


def fit(b, keys):
    h = setup((np.arange(b.columns) < b.sites).astype(float))
    add(h, b.rows[keys], b.rhs[keys])
    x, y, _ = solve(h)
    return float(b.base + sum(x[: b.sites])), x, y


def find(root, bank, start, probe, dest):
    old = np.load(origin(root, "q1") / "q1-round.npz")
    t = time.process_time()
    b = bank
    charged = start["active"]
    wanted = np.array(probe["new"])
    require(len(b.rhs) == NEW + 360, "unexpected expansion")
    value, x, y = fit(b, charged)
    require(abs(value - float(GOAL)) < 1e-7, "baseline")
    initial = basis(b, charged, y)
    da, xa = scaled(b, old["x"])
    first = slack(b, da, xa)
    value, x, y = fit(b, np.r_[charged, np.arange(NEW, len(b.rhs))])
    require(abs(value - float(GOAL)) < 1e-7, "cut-only")
    db, xb = scaled(b, x)
    last = slack(b, db, xb)
    print(
        "single bound",
        min(first[:NEW]),
        min(last[charged]),
        min(last[NEW:]),
        sum(last < 0),
        da,
        db,
        flush=True,
    )
    records = []
    selected = wanted.copy()
    for i in wanted:
        use = np.r_[charged, selected[selected != i]]
        value, x, y = fit(b, use)
        print("drop", i, value, flush=True)
        if value > float(GOAL) + 1e-7:
            selected = selected[selected != i]
        else:
            d, x = scaled(b, x)
            sl = slack(b, d, x)
            require(min(sl[use]) >= 0 and sl[i] < 0, "bad deletion")
            records.append([int(i), d, x.tolist()])
    value, x, y = fit(b, np.r_[charged, selected])
    terms = basis(b, np.r_[charged, selected], y)
    output = {
        "premise": digest(dest.parent / "start.npz"),
        "active": charged.tolist(),
        "prefix": initial,
        "old": [da, xa.tolist()],
        "new": [db, xb.tolist()],
        "selected": selected.tolist(),
        "payments": terms,
        "deletions": records,
        "cpu": time.process_time() - t,
    }
    dest.write_text(json.dumps(output) + "\n")


def check(b, dest):
    obj = json.loads(dest.read_text())
    require(digest(dest.parent / "start.npz") == obj["premise"], "state pin")
    old = np.load(dest.parent / "start.npz")["active"]
    require(old.tolist() == obj["active"], "active")
    keys = set(old)
    value = dual(b, keys, obj["prefix"])
    require(value == GOAL and max(keys) < NEW, "prefix dual")
    subset = obj["selected"]
    require(len(set(subset)) == len(subset) and not set(subset) & keys, "bundle")
    first = slack(b, obj["old"][0], np.array(obj["old"][1], np.int64))
    second = slack(b, obj["new"][0], np.array(obj["new"][1], np.int64))
    require(
        min(first[:NEW]) >= 0 and min(second[old]) >= 0 and min(second[NEW:]) >= 0,
        "singleton witnesses",
    )
    require({i for i, d, y in obj["deletions"]} == set(subset), "coverage")
    for i, d, y in obj["deletions"]:
        sl = slack(b, d, np.array(y, np.int64))
        require(
            min(sl[list(keys | (set(subset) - {i}))]) >= 0 and sl[i] < 0,
            "missing witness",
        )
    higher = dual(b, keys | set(subset), obj["payments"])
    require(higher > value, "gain")
    print("exact", value, subset, higher, float(higher), flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    folder = a.out / "q1-to-cap-r0"
    b = get_bank(a.root, "cap-r0")
    dest = folder / "exact.json"
    if not a.check:
        find(
            a.root,
            b,
            np.load(folder / "start.npz"),
            json.loads((folder / "pricing.json").read_text())["probes"][1],
            dest,
        )
    check(b, dest)
