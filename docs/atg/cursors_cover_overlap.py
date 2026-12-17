"""Exhaustive overlapping support tests via weighted product-graph MSTs.

Coordinates tagged x belong only to the left support, y only to the
right and s to both. The union score therefore counts s twice.
"""

import itertools
from functools import cache

from memory_parity_merge import require


def words(shape):
    return list(itertools.product(*(range(s) for s in shape)))


def root(parents, i):
    while parents[i] != i:
        i = parents[i]
    return i


@cache
def exact(shape, weights):
    # For every subset of allowed vertices, take the MST on induced unit
    # edges. Minimize over all supersets of each observed set to permit
    # hidden words. This also handles two-unit shared edges correctly.
    domain = words(shape)
    edges = []
    for i, x in enumerate(domain):
        for j, y in enumerate(domain[:i]):
            diff = [w for a, b, w in zip(x, y, weights, strict=True) if a != b]
            if len(diff) == 1:
                edges.append((diff[0], i, j, 1 << i | 1 << j))
    edges.sort()
    size = 1 << len(domain)
    require(size <= 65536, "exhaustive product too large")
    table = [1000] * size
    for allowed in range(size - 1, 0, -1):
        parent = list(range(len(domain)))
        need = allowed.bit_count() - 1
        score = 0
        for weight, x, y, bits in edges:
            if bits & allowed != bits:
                continue
            u = root(parent, x)
            v = root(parent, y)
            if u != v:
                parent[u] = v
                need -= 1
                score += weight
                if not need:
                    break
        best = score if need == 0 else 1000
        rest = (size - 1) ^ allowed
        while rest:
            bit = rest & -rest
            best = min(best, table[allowed | bit])
            rest ^= bit
        require(best < 1000, "disconnected product")
        table[allowed] = best
    return table


def projection(shape, kinds, exclusive):
    axes = [k for k, letter in enumerate(kinds) if letter in ("s", exclusive)]
    side = tuple(shape[k] for k in axes)
    ids = {word: i for i, word in enumerate(words(side))}
    labels = [ids[tuple(x[k] for k in axes)] for x in words(shape)]
    return labels, len(ids), exact(side, (1,) * len(side))


def audit(shape, kinds):
    left, n, a = projection(shape, kinds, "x")
    right, m, b = projection(shape, kinds, "y")
    rhs = exact(shape, tuple(2 if x == "s" else 1 for x in kinds))
    once = exact(shape, (1,) * len(shape))
    positive = tight = wrong = strict = 0
    example = None
    for mask in range(1, len(rhs)):
        merged = list(range(n + m))
        first = second = rank = 0
        bits = mask
        while bits:
            bit = bits & -bits
            i = bit.bit_length() - 1
            first |= 1 << left[i]
            second |= 1 << right[i]
            u = root(merged, left[i])
            v = root(merged, n + right[i])
            if u == v:
                rank += 1
            else:
                merged[u] = v
            bits ^= bit
        claim = a[first] + b[second] + rank
        require(
            claim <= rhs[mask],
            f"counterexample {shape} {kinds} {mask} {claim} {rhs[mask]}",
        )
        require(not rank or "x" in kinds and "y" in kinds, "unexpected nested rank")
        if not rank:
            continue
        positive += 1
        tight += claim == rhs[mask]
        strict += claim > mask.bit_count() - 1
        if claim > once[mask]:
            wrong += 1
            if example is None:
                rows = [word for i, word in enumerate(words(shape)) if mask >> i & 1]
                example = (rows, claim, once[mask], rhs[mask])
    print(
        shape, kinds, len(rhs) - 1, positive, tight, strict, wrong, example, flush=True
    )
    return (len(rhs) - 1, positive, tight, strict, wrong)


if __name__ == "__main__":
    cases = [
        ((2, 2, 2), "xsy"),
        ((2, 2, 2, 2), "xxsy"),
        ((2, 2, 2, 2), "xssy"),
        ((4, 2, 2), "xsy"),
        ((2, 4, 2), "xsy"),
        ((3, 2, 2), "xsy"),
        ((2, 3, 2), "xsy"),
        ((2, 2, 2, 2), "xxyy"),
        ((2, 2, 2), "xss"),
        ((2, 2), "ss"),
    ]
    print(
        "shape axes subsets positive_rank tight_positive above_distinct invalid_if_shared_once first_negative"
    )
    totals = [sum(col) for col in zip(*(audit(*item) for item in cases), strict=True)]
    print("total", totals)
    require(totals[-1] > 0, "negative control failed")
