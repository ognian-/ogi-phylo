"""Price nominated prime powers and the complete finite quotient where possible."""

import argparse
import csv
import json
from fractions import Fraction
from heapq import heappop, heappush
from math import ceil, gcd, lcm, log2, prod
from pathlib import Path

from geo_residue import price, profiles


def shortest(mod, b, paid, recipe=None):
    """Price the same finite group by a shortest path with one arc per paid copy."""
    if not any(b):
        return Fraction(0), 0
    unit = lcm(*(c.denominator for _, c in paid))
    weights = [(v, int(c * unit)) for v, c in paid]
    assert all(c >= 0 for _, c in weights)
    # A cyclic group avoids building one-element tuples in a large inner loop.
    if len(mod) == 1:
        weights = [(v[0], w) for v, w in weights]
        start = 0
        target = b[0]
    else:
        start = (0,) * len(mod)
        target = b
    queue = [(0, start)]
    labels = {start: 0}
    parent = {}
    steps = 0
    while queue:
        value, x = heappop(queue)
        if value != labels[x]:
            continue
        if x == target:
            if recipe is not None:
                while x != start:
                    x, idx = parent[x]
                    recipe.append(idx)
            return Fraction(value, unit), steps
        steps += len(weights)
        for idx, (move, w) in enumerate(weights):
            y = (
                (x + move) % mod[0]
                if len(mod) == 1
                else tuple((a + m) % g for a, m, g in zip(x, move, mod, strict=True))
            )
            if y not in labels or labels[y] > value + w:
                labels[y] = value + w
                if recipe is not None:
                    parent[y] = x, idx
                heappush(queue, (value + w, y))
    raise ValueError("unreachable affine syndrome")


def powers(n):
    p = 2
    while n > 1:
        if p * p > n:
            p = n
        q = 1
        while not n % p:
            n //= p
            q *= p
            yield q
        p += 1


def reduce_group(mod, b, paid, q):
    factors = [(i, gcd(q, d)) for i, d in enumerate(mod) if gcd(q, d) > 1]

    def reduced(x):
        return tuple(x[i] % d for i, d in factors)

    costs = {}
    for v, w in paid:
        key = reduced(v)
        if any(key):
            costs[key] = min(w, costs.get(key, w))
    return tuple(d for _, d in factors), reduced(b), list(costs.items())


def measure(mod, b, paid):
    charge, arcs = shortest(mod, b, paid)
    widths, _ = profiles(mod, b, paid)
    if max(widths) <= 4096 and sum(widths[:-1]) * max(mod, default=1) <= 500000:
        result, checked, transitions = price(mod, b, paid)
        assert result == charge and widths == checked
    else:
        transitions = None
    return charge, arcs, max(widths), sum(map(log2, widths)), transitions


def audit(item):
    exponent = item["exponent"]
    mods = {2, 3, 4, 5, 7, 8, 9, 25}
    if exponent:
        mods.update(powers(exponent))
        mods.add(exponent)
    group = tuple(item["group"])
    b = tuple(item["b"])
    paid = [(tuple(v), Fraction(w)) for v, w in item["paid"]]
    total = Fraction(item["total"])
    rows = []
    for q in sorted(mods):
        if q < 2:
            continue
        mod, syndrome, coins = reduce_group(group, b, paid, q)
        predicted = any(x % gcd(q, d) for d, x in item["smith"])
        assert predicted == any(syndrome)
        charge, arcs, peak, integral, steps = measure(mod, syndrome, coins)
        assert predicted == (charge > 0)
        rows.append(
            {
                "dataset": item["dataset"],
                "label": item["label"],
                "q": q,
                "group_size": prod(mod),
                "columns": len(coins),
                "obstructed": int(predicted),
                "charge": charge,
                "shortest_arcs": arcs,
                "peak": peak,
                "sum_bits": integral,
                "trellis_transitions": steps,
                "rounded": ceil(total + charge),
            }
        )
    ref = max(r["charge"] for r in rows if r["q"] in (2, 3, 5))
    best = max(r["charge"] for r in rows)
    if exponent:
        assert (
            exponent == 1
            or next(r["charge"] for r in rows if r["q"] == exponent) == best
        )
    summary = {
        "dataset": item["dataset"],
        "label": item["label"],
        "base": total,
        "exponent": exponent,
        "size": prod(group) if exponent else None,
        "residual_235": ref,
        "best": best,
        "first_best": next(r["q"] for r in rows if r["charge"] == best),
        "ceil_235": ceil(total + ref),
        "ceil_best": ceil(total + best),
    }
    return rows, summary


def write(path, rows):
    with path.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]), delimiter="\t")
        writer.writeheader()
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    out = parser.parse_args().out
    rows = []
    summary = []
    for path in sorted((out / "ledgers").glob("*.json")):
        results, case = audit(json.loads(path.read_text()))
        print(path.stem, *list(case.values())[2:], flush=True)
        rows.extend(results)
        summary.append(case)
    write(out / "prices.tsv", rows)
    write(out / "summary.tsv", summary)


if __name__ == "__main__":
    main()
