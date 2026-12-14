"""Repack archived supports and propose mixed integer cuts via modular elimination."""

import argparse
import json
from collections import Counter
from math import ceil, lcm
from pathlib import Path

from hybrid import ARCHIVE, Ledger, exact
from hybrid_search import encode, propose, seed


def scaled(row, rhs):
    return lcm(rhs.denominator, *(c.denominator for c in row.values()))


def prepare(rows, prices):
    # Work in the quotient by zero-priced columns of the current numerical
    # minimizer. Errors here can affect discovery but cannot weaken replay.
    active = sorted((v for v in prices if prices[v] > 1e-8), key=lambda v: -prices[v])
    ix = {v: i for i, v in enumerate(active)}
    items = []
    for k, (row, debit) in rows.items():
        lhs = sum(float(c) * prices[v] for v, c in row.items())
        if lhs - debit > 1e-6:
            continue
        d = scaled(row, debit)
        r = {ix[v]: int(c * d) for v, c in row.items() if v in ix}
        if r:
            items.append((len(r), len(row), k, r, int(d * debit)))
    return sorted(items, key=lambda t: t[:2]), [prices[v] for v in active]


def axpy(dst, src, scale, p):
    for k, v in src.items():
        a = (dst.get(k, 0) + scale * v) % p
        if a:
            dst[k] = a
        else:
            dst.pop(k, None)


def separate(items, cost, p):
    piv = {}
    best = {}
    for _, _, k, r, z in items:
        v = {i: x % p for i, x in r.items() if x % p}
        active = {k: 1}
        if len(v) > 64:
            continue
        while True:
            if z % p and len(active) <= 12:
                inv = pow(z, -1, p)
                # Normalize RHS residue to 1. Its rounding adds (p-1)/p.
                # Deduct the simultaneous increase in the LHS at this point.
                gap = (
                    p - 1 - sum(cost[i] * ((-inv * x) % p) for i, x in v.items())
                ) / p
                if gap > 1e-6:
                    terms = tuple((s, (a * inv) % p) for s, a in active.items())
                    best[terms] = gap
            if not v:
                break
            j = min(v)
            if j not in piv:
                piv[j] = v, z, active
                break
            b, t, w = piv[j]
            coef = -(v[j] * pow(b[j], -1, p)) % p
            axpy(v, b, coef, p)
            z = (z + coef * t) % p
            axpy(active, w, coef, p)
    return sorted(best, key=lambda t: -best[t])


def cg(rowset, p, terms):
    total = Counter()
    debit = 0
    for k, m in terms:
        r, z = rowset[k]
        d = scaled(r, z)
        debit += m * int(z * d)
        for v, c in r.items():
            total[v] += m * int(c * d)
    return {k: (v + p - 1) // p for k, v in total.items() if (v + p - 1) // p}, (
        debit + p - 1
    ) // p


def run(name, archive, inputs, passes):
    ledger = Ledger(name, archive)
    rows = seed(ledger)
    for saved in inputs:
        if name not in saved:
            continue
        proof = saved[name]
        selected = ledger.decode(proof["terms"])
        assert str(exact(ledger.base, selected)[0]) == proof["total"]
        # A saved matched control includes zero-mass rows from its frozen pool.
        extras = ledger.decode([["m", idx, 1, 1] for idx in proof.get("unused", [])])
        for k, (r, z, _) in (selected | extras).items():
            if k[0] == "m" and (k not in rows or rows[k][1] < z):
                rows[k] = r, z
    for it in range(passes + 1):
        tot, masses, prices = propose(ledger, rows)
        old = len(rows)
        print(
            name,
            it,
            tot,
            ceil(tot),
            len(rows),
            sum(k[0] == "g" for k in masses),
            flush=True,
        )
        if it == passes:
            break
        items, cost = prepare(rows, prices)
        for p in (2, 3, 5, 7, 11, 13):
            for terms in separate(items, cost, p)[:300]:
                if any(k[0] == "g" for k, m in terms):
                    continue
                r, z = cg(rows, p, terms)
                if z - sum(c * prices[v] for v, c in r.items()) > 1e-5:
                    rows["g", (p, terms)] = r, z
        if len(rows) == old:
            break
    return encode(ledger, rows, masses, tot)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, default=ARCHIVE)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--passes", type=int, default=3)
    parser.add_argument("--case", action="append")
    parser.add_argument("inputs", nargs="+", type=Path)
    args = parser.parse_args()
    inputs = [json.loads(path.read_text()) for path in args.inputs]
    names = args.case or sorted(set().union(*(set(d) for d in inputs)))
    print("case pass objective ceil row_count rounded_rows_selected")
    result = {name: run(name, args.archive, inputs, args.passes) for name in names}
    with args.out.open("x") as f:
        json.dump(result, f, separators=(",", ":"))
        f.write("\n")


if __name__ == "__main__":
    main()
