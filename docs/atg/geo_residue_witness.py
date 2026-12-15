"""Nonnegative paid and signed free solutions, checked without trusting a normal form."""

import argparse
import csv
import json
from collections import Counter
from fractions import Fraction
from math import ceil, gcd
from pathlib import Path

import residue
from geo_residue import dot, scaled_add, smith
from geo_residue_archive import systems
from geo_residue_price import shortest, write


def recover(cols, b, q=None):
    free = {tuple(sorted(v.items())): j for j, (v, w) in enumerate(cols) if not w}
    indices = list(free.values())
    operations, pivots = [], []
    form = smith(len(b), map(dict, free), (operations, pivots))
    if q is None:
        q = form[-1][0] or 4
    factors = [(gcd(q, d), r) for d, r in form if gcd(q, d) > 1]

    def project(col):
        return tuple(dot(r, col) % g for g, r in factors)

    paid = {}
    for j, (v, w) in enumerate(cols):
        if not w:
            continue
        key = project(v)
        if any(key):
            paid[key] = min((w, j), paid.get(key, (w, j)))
    ids = [j for w, j in paid.values()]
    recipe = []
    charge, _ = shortest(
        tuple(g for g, r in factors),
        project(b),
        [(v, w) for v, (w, j) in paid.items()],
        recipe,
    )
    result = Counter(ids[i] for i in recipe)
    missing = dict(b)
    for j, n in result.items():
        scaled_add(missing, cols[j][0], -n)
    coeff = Counter()
    for i, (d, row) in enumerate(form):
        value = dot(row, missing)
        if (d and value % d) or (not d and value):
            return None
        if d:
            coeff[pivots[i]] = value // d
    for k, j, multiple in reversed(operations):
        coeff[j] -= multiple * coeff[k]
    result.update({indices[j]: a for j, a in coeff.items() if a})
    return {"q": q, "price": str(charge), "solution": sorted(result.items())}


def verify(cols, b, record):
    # Identity in the original coordinates. No Smith, cut profile or trellis needed.
    sums = [0] * len(b)
    price = Fraction(0)
    seen = set()
    for j, x in record["solution"]:
        assert (
            type(j) is int and type(x) is int and j not in seen and 0 <= j < len(cols)
        )
        seen.add(j)
        col, w = cols[j]
        assert w >= 0 and (x >= 0 or w == 0)
        price += w * x
        for i, k in col.items():
            sums[i] += x * k
    assert all(v == b[i] for i, v in enumerate(sums))
    assert price == Fraction(record["price"])
    return price


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    folder = args.out / "witness"
    folder.mkdir(exist_ok=True)
    records = []
    with (args.out / "summary.tsv").open() as f:
        summary = {
            (r["dataset"], r["label"]): r for r in csv.DictReader(f, delimiter="\t")
        }
    with (args.out / "prices.tsv").open() as f:
        prices = {
            (r["dataset"], r["label"], int(r["q"])): Fraction(r["charge"])
            for r in csv.DictReader(f, delimiter="\t")
        }
    for d, tag, (value, cols, b) in systems(
        Path(__file__).resolve().parents[3] / "ogi-phylo-results", args.out
    ):
        path = folder / f"{d}-{tag}.json"
        if not args.check:
            path.write_text(json.dumps(recover(cols, b)) + "\n")
        record = json.loads(path.read_text())
        if record is None:
            print(d, tag, "unresolved", flush=True)
            continue
        price = verify(cols, b, record)
        ref = summary[d, tag]
        assert value == Fraction(ref["base"])
        assert price == Fraction(ref["best"])
        assert ceil(value + price) == int(ref["ceil_235"])
        if args.check:

            def mod(col, p):
                return {i: x % p for i, x in col.items() if x % p}

            for p in (2, 3, 5):
                charge, _ = residue.trellis(
                    [(mod(v, p), w) for v, w in cols], mod(b, p), p, 4096
                )
                assert charge == prices[d, tag, p]
        records.append(
            {
                "dataset": d,
                "label": tag,
                "q": record["q"],
                "cost": price,
                "signed_support": len(record["solution"]),
                "max_ceil": ceil(value + price),
            }
        )
        print(d, tag, price, len(record["solution"]), ceil(value + price), flush=True)
    assert len(records) == len(summary)
    if not args.check:
        write(args.out / "witness.tsv", records)


if __name__ == "__main__":
    main()
