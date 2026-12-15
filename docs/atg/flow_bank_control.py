"""Exact LP sandwiches on a retrospective pool of selected and historical supports."""

import argparse
import json
from fractions import Fraction
from math import ceil
from pathlib import Path

import flow_bank
import hybrid
import hybrid_refine as hr
import hybrid_search as hs


def width(k):
    if k[0] == "m":
        return len({i for i, j in k[1]})
    if k[0] == "g":
        return max(width(c) for c, m in k[1][1])
    return 0


def sandwich(x, rows):
    z, masses, prices = hs.propose(x, rows)
    record = hs.encode(x, rows, masses, z)
    point = {
        k: Fraction(float(v)).limit_denominator(max(100000, 2 * z.denominator))
        for k, v in prices.items()
        if v > 1e-8
    }

    # First fix any rounding deficits on occurrence-only rows. Site repairs
    # then fix all remaining inequalities, since site coefficients are nonnegative.
    def short(a, h):
        return h - sum(c * point.get(k, 0) for k, c in a.items())

    for site in (False, True):
        for a, h in rows.values():
            if any(type(k) is int for k in a) != site:
                continue
            deficit = short(a, h)
            if deficit > 0:
                v = next(k for k in a if (type(k) is int) == site and a[k] > 0)
                point[v] = point.get(v, 0) + Fraction(deficit, a[v])
    assert min(point.values()) >= 0
    assert all(short(a, h) <= 0 for a, h in rows.values())
    top = x.base + sum(v for k, v in point.items() if type(k) is int)
    assert top >= z
    print(
        x.name,
        len(rows),
        z,
        ceil(z),
        top,
        ceil(top),
        z == top,
        max(v.denominator for v in point.values()),
        flush=True,
    )
    record.update(
        upper=str(top),
        point=[(k, v.numerator, v.denominator) for k, v in point.items()],
        rows=len(rows),
    )
    return record


def check(x, rows, record):
    """Verify both sides of the finite LP without running a solver."""
    assert __debug__ and record["rows"] == len(rows)
    selected = x.decode(record["terms"])
    z = hybrid.exact(x.base, selected)[0]
    assert z == Fraction(record["total"])
    for k, (a, h, _) in selected.items():
        if k[0] == "g":
            ingredients = []
            for kind, idx, m in json.loads(k[2]):
                encoded = x.decode([[kind, idx, 1, 1]], allow_round=False)
                (child,) = encoded
                ingredients.append((child, m))
            k = "g", (k[1], tuple(ingredients))
        assert k in rows and rows[k][0] == a and rows[k][1] >= h
    point = {}
    for key, n, d in record["point"]:
        k = key if type(key) is int else tuple(key)
        assert k not in point and n > 0 and d > 0
        point[k] = Fraction(n, d)
    assert all(
        sum(c * point.get(v, 0) for v, c in a.items()) >= h for a, h in rows.values()
    )
    top = x.base + sum(v for k, v in point.items() if type(k) is int)
    assert z == top == Fraction(record["upper"])
    print("verified LP", x.name, len(rows), z, ceil(z), z == top, flush=True)


def run(name, out, pools, verify_only, cut_control):
    out.mkdir(exist_ok=True, parents=True)
    x, rows, _ = flow_bank.load(name, out, pools)
    for k in rows:
        if k[0] == "g":
            rows[k] = hr.cg(rows, *k[1])
    for limit in (16, "pure", 0) if cut_control else (4, 6, 10, 0):
        group = {
            k: r
            for k, r in rows.items()
            if not limit
            or limit == "pure"
            and (k[0] != "g" or len({child[0] for child, _ in k[1][1]}) == 1)
            or type(limit) is int
            and k[0] != "g"
            and width(k) <= limit
        }
        print("limit", limit, end=" ", flush=True)
        path = out / f"{name}.{limit}.json"
        if not verify_only:
            record = sandwich(x, group)
            path.write_text(json.dumps({name: record}, separators=(",", ":")) + "\n")
        check(x, group, json.loads(path.read_text())[name])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("name")
    parser.add_argument("pools", nargs="+", type=Path)
    parser.add_argument("--verify-only", action="store_true")
    parser.add_argument("--cut-control", action="store_true")
    args = parser.parse_args()
    run(args.name, args.out, args.pools, args.verify_only, args.cut_control)
