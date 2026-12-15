"""Small independent exhaustive controls and complete ordering comparison."""

import argparse
import json
from collections import Counter
from fractions import Fraction
from itertools import combinations, pairwise, permutations, product
from math import gcd, lcm, log2, pi, prod, sqrt
from pathlib import Path
from random import Random

from geo_residue import Subgroup, free_form, obstruction, price, quotient
from geo_residue_price import shortest, write
from geo_residue_witness import recover, verify


def example():
    cols = []
    b = {}
    for i in [0, 2]:
        cols.extend(
            [
                ({i: 2, i + 1: 2}, 0),
                ({i: 1, i + 1: 3}, 0),
                ({i: -1}, Fraction(1, 4)),
                ({i + 1: -1}, Fraction(1, 4)),
            ]
        )
        b[i] = 2
        b[i + 1] = 4
    return cols, b


def dense(cols, b, q):
    return (
        (q,) * len(b),
        tuple(x % q for x in b.values()),
        [(tuple(c.get(i, 0) % q for i in range(len(b))), w) for c, w in cols],
    )


def exhaustive(cols, b, q):
    """Independently enumerate every residue vector in the original coordinates."""
    m, target, coins = dense(cols, b, q)
    optimum = None
    n = len(coins)
    cuts = [set() for _ in range(n + 1)]
    for x in product(range(q), repeat=n):
        left = [(0,) * len(m)]
        cost = 0
        for a, (v, w) in zip(x, coins, strict=True):
            left.append(
                tuple((s + a * y) % q for s, y in zip(left[-1], v, strict=True))
            )
            cost += a * w
        if left[-1] == target:
            optimum = cost if optimum is None else min(optimum, cost)
            for s, seen in zip(left, cuts, strict=True):
                seen.add(s)
    form = free_form(len(b), cols)
    divisors = [d for d, _ in form]
    assert all(not d if not prev else d % prev == 0 for prev, d in pairwise(divisors))
    assert bool(obstruction(form, b, q)) == (optimum != 0)
    # Compare free-image sizes without Smith reduction.
    group = {(0,) * len(b)}
    for v, w in coins:
        if not w:
            group = {
                tuple((a + j * u) % q for a, u in zip(x, v, strict=True))
                for x in group
                for j in range(q)
            }
    assert len(group) == prod(q // gcd(q, d) for d in divisors)
    for problem in [(m, target, coins), quotient(form, cols, b, q)]:
        try:
            actual, widths, _ = price(*problem, cap=100000)
        except ValueError:
            assert optimum is None
            continue
        assert actual == optimum == shortest(*problem)[0]
        if problem == (m, target, coins):
            assert widths == list(map(len, cuts))
    return optimum


def random_checks():
    rng = Random(20261215)
    counts = Counter()
    for q in (2, 3, 4, 5, 6, 8, 9, 10, 12):
        for trial in range(24):
            m = rng.randrange(1, 4)
            n = rng.randrange(1, 5 if q <= 6 else 4)
            cols = [
                (
                    {i: rng.randrange(-4, 5) for i in range(m)},
                    Fraction(rng.choice((0, 0, 1, 2, 3)), rng.choice((1, 2, 3))),
                )
                for _ in range(n)
            ]
            target = {i: rng.randrange(-5, 6) for i in range(m)}
            if trial % 3 == 0:
                x = [rng.randrange(q) for _ in range(n)]
                target = {
                    i: sum(c[i] * j for (c, _), j in zip(cols, x, strict=True))
                    for i in range(m)
                }
            result = exhaustive(cols, target, q)
            counts[
                "infeasible" if result is None else "free" if result == 0 else "paid"
            ] += 1
    return dict(counts)


def all_widths(mod, coins):
    # Test the predicted cut size against direct subgroup enumeration for every subset.
    n = len(coins)
    images = {}
    for mask in range(1 << n):
        cols = [coins[i][0] for i in range(n) if mask >> i & 1]
        images[mask] = Subgroup(mod, cols).size
        direct = {(0,) * len(mod)}
        for v in cols:
            direct = {
                tuple((a + j * u) % q for a, u, q in zip(x, v, mod, strict=True))
                for x in direct
                for j in range(lcm(*mod))
            }
        assert images[mask] == len(direct)
    full = (1 << n) - 1
    return {i: images[i] * images[full ^ i] // images[full] for i in images}


def orders(cols, b, out):
    mod, target, coins = dense(cols, b, 4)
    widths = all_widths(mod, coins)
    n = len(coins)
    atom = [
        lcm(*(q // gcd(q, a) for q, a in zip(mod, v, strict=True))) for v, _ in coins
    ]

    def score(order):
        mask = 0
        transitions = 0
        profile = [1]
        for j in order:
            transitions += widths[mask] * atom[j]
            mask |= 1 << j
            profile.append(widths[mask])
        return profile, max(profile), sum(map(log2, profile)), transitions

    hist = Counter(score(order)[1:] for order in permutations(range(n)))
    write(
        out / "histogram.tsv",
        [
            {"peak": a, "sum_bits": b0, "transitions": c, "orders": count}
            for (a, b0, c), count in sorted(hist.items())
        ],
    )
    adj = {
        i: {j for j in range(n) if i != j and set(cols[i][0]) & set(cols[j][0])}
        for i in range(n)
    }

    def choose(mode):
        seen = []
        links = {i: s.copy() for i, s in adj.items()}
        mask = 0
        while links:
            if mode == "greedy":
                v = min(links, key=lambda k: (widths[mask | 1 << k], k))
            elif mode == "min_fill":
                v = min(
                    links,
                    key=lambda k: (
                        sum(y not in links[x] for x, y in combinations(links[k], 2)),
                        len(links[k]),
                        k,
                    ),
                )
                for x, y in combinations(links[v], 2):
                    links[x].add(y)
                    links[y].add(x)
            else:
                v = min(links, key=lambda k: (not any(j in adj[k] for j in seen), k))
            seen.append(v)
            mask |= 1 << v
            for neighbor in links.pop(v):
                links[neighbor].remove(v)
        return seen

    def trial(tag, order, loc=None):
        profile, peak, bits, transitions = score(order)
        value, checked, attempted = price(mod, target, [coins[i] for i in order])
        assert value == 1 and profile == checked and attempted == transitions
        integral = None
        if loc is not None:
            clean = sorted(loc)
            integral = sqrt(2 * pi) * sum(
                (clean[i] - clean[i - 1]) * log2(profile[i])
                for i in range(1, len(profile) - 1)
            )
        return {
            "method": tag,
            "gaussian_bits": integral,
            "order": " ".join(map(str, order)),
            "peak": peak,
            "sum_bits": bits,
            "transitions": attempted,
            "charge": value,
        }

    samples = [trial(mode, choose(mode)) for mode in ("walk", "min_fill", "greedy")]
    samples.append(trial("interleave", [0, 4, 1, 5, 2, 6, 3, 7]))
    rng = Random(149)
    for _ in range(128):
        shuffled = rng.sample(range(n), n)
        # Embed variables at absolute-coefficient barycentres of equation unit vectors.
        points = [rng.gauss(0, 1) for _ in b]
        loc = [
            sum(abs(a) * points[i] for i, a in v.items()) / sum(map(abs, v.values()))
            for v, _ in cols
        ]
        samples.append(trial("random", shuffled, loc))
        samples.append(trial("Gaussian", sorted(range(n), key=loc.__getitem__), loc))
    write(out / "orders.tsv", samples)
    return sum(hist.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    out = parser.parse_args().out
    out.mkdir(exist_ok=True, parents=True)
    if not __debug__:
        raise RuntimeError("Enable assertions for checking")
    cols, b = example()
    # Enumerating 0..4 suffices since a feasible total of four is known.
    integer = min(
        sum(x)
        for x in product(range(5), repeat=4)
        if all(
            2 * x[i] + x[i + 1] >= 2 and 2 * x[i] + 3 * x[i + 1] >= 4 for i in [0, 2]
        )
    )
    assert integer == 4
    for q in (2, 3, 4):
        assert exhaustive(cols, b, q) == int(q == 4)
    record = recover(cols, b)
    assert verify(cols, b, record) == 1
    for bad in [
        {**record, "price": "0"},
        {**record, "solution": record["solution"][:-1]},
    ]:
        try:
            verify(cols, b, bad)
        except AssertionError:
            continue
        raise AssertionError("altered cap witness passed")
    assert price(*dense(cols, b, 4), cap=1)[0] is None
    # A single slack variable enforces the same extra unit at moduli 2,3 and 6.
    for q in (2, 3, 6):
        assert exhaustive([({0: 1}, 1)], {0: 1}, q) == 1
    results = {
        "integer": integer,
        "random": random_checks(),
        "orders": orders(cols, b, out),
    }
    print(json.dumps(results))
    (out / "checks.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
