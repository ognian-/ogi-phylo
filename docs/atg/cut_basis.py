"""Graphic rank exclusions on the archived d10 pivot. No topology optimization or tree enumeration."""

import hashlib
from collections import Counter
from itertools import combinations, product
from pathlib import Path

FIXTURE = (
    Path(__file__).resolve().parents[3]
    / "ogi-phylo-results/topology-native-port.XbBPZMJT/d10-symbolic-fixture.txt"
)


def fixture():
    raw = FIXTURE.read_bytes()
    if (
        hashlib.sha256(raw).hexdigest()
        != "847d4f44dda5a332bd8a4ebf2c2bd0f5244da5d9588636ef62a20fac0cd0be33"
    ):
        raise ValueError("unexpected fixture")
    it = iter(map(int, raw.split()))

    def take(n):
        return [next(it) for _ in range(n)]

    k, fl, lo, hi, n, m, scopes = take(7)
    assert (k, fl, lo, hi, n, m, scopes) == (6, 12, 13, 13, 13, 298, 7)
    g = take(n)
    points = take(m)
    cuts = []
    for _ in range(scopes):
        a, b = take(2)
        masks = [
            sum(x << (64 * j) for j, x in enumerate(take((m + 63) // 64))) for _ in range(a + b)
        ]
        cuts.append(set(masks[:a]))  # deliberately ignore forbidden cuts
    assert next(it, None) is None and set(points) == set(range(n))
    return k, g, points, cuts


def graph(width, values):
    return [
        (u, v)
        for u, v in combinations(range(len(values)), 2)
        if sum(((values[u] ^ values[v]) >> (2 * i)) & 3 != 0 for i in range(width)) == 1
    ]


def rank(n, edges, mask):
    """Graphic rank by union-find."""
    p = list(range(n))

    def root(i):
        while p[i] != i:
            i = p[i]
        return i

    result = 0
    for i, (u, v) in enumerate(edges):
        if mask >> i & 1:
            u, v = root(u), root(v)
            if u != v:
                p[u] = v
                result += 1
    return result


def tree_count(n, edges):
    """Independent size control via a Laplacian cofactor. Vertices are indexed occurrences."""
    matrix = [[0] * n for _ in range(n)]
    for i, j in edges:
        matrix[i][i] += 1
        matrix[j][j] += 1
        matrix[i][j] -= 1
        matrix[j][i] -= 1
    previous = 1
    for k in range(n - 2):
        pivot = matrix[k][k]
        assert pivot > 0
        for i in range(k + 1, n - 1):
            for j in range(k + 1, n - 1):
                top = matrix[i][j] * pivot - matrix[i][k] * matrix[k][j]
                assert top % previous == 0
                matrix[i][j] = top // previous
        previous = pivot
    return matrix[n - 2][n - 2]


def options(n, edges, copies, points, cut):
    """All possible sides with one exceptional vertex. Copies include the extra vertex."""
    required = [0] * n
    for t, i in enumerate(points):
        required[i] |= 1 << (cut >> t & 1)
    mixed = [i for i in range(n - 1) if required[i] == 3 and i not in copies]
    if len(mixed) > 1:
        return set()
    allowed = set()
    for hub in mixed or range(n):
        for choice in product((1, 2), repeat=len(copies)):
            side = required.copy()
            for i, b in zip(copies, choice):
                side[i] = b
            side[hub] = 3
            # Relax assignments independently for each cut. A copy need not carry a name.
            if len(copies) == 2 and required[copies[0]] & ~(side[copies[0]] | side[copies[1]]):
                continue
            assert all(side)
            allowed.add(sum(1 << i for i, (a, b) in enumerate(edges) if side[a] & side[b]))
    return allowed


def exclude(width, labels, points, scopes, extra):
    n = len(labels) + 1
    edges = graph(width, labels + [extra])
    copies = [i for i, v in enumerate(labels + [extra]) if v == extra]
    full = (1 << len(edges)) - 1
    memo = {}

    def spans(mask):
        if mask not in memo:
            memo[mask] = rank(n, edges, mask) == n - 1
        return memo[mask]

    assert spans(full)
    cache = {}

    def menu(cut):
        if cut not in cache:
            cache[cut] = {a for a in options(n, edges, copies, points, cut) if spans(a)}
        return cache[cut]

    def proof(scope):
        restrictive = []
        for c in sorted(scope):
            masks = menu(c)
            if not masks:
                return (c,)
            if full not in masks:
                restrictive.append(c)
        for c, d in combinations(restrictive, 2):
            if not any(spans(a & b) for a in sorted(menu(c)) for b in sorted(menu(d))):
                return c, d
        return ()

    common = proof(set.intersection(*scopes))
    cases = [common or proof(s) for s in scopes]
    return tree_count(n, edges), len(memo), common, cases


def main():
    width, labels, points, scopes = fixture()
    axes = [sorted({x >> 2 * i & 3 for x in labels}) for i in range(width)]
    candidates = [sum(x << 2 * i for i, x in enumerate(z)) for z in product(*axes)]
    families = [
        x for x in candidates if any(b == len(labels) for a, b in graph(width, labels + [x]))
    ]
    assert set(labels) <= set(families) and len(families) == 45
    tests = trees = 0
    shared = Counter()
    outcomes = Counter()
    print("extra_code trees distinct_rank_checks common_arity scope_proofs_hex")
    for x in sorted(families):
        count, checks, common, proofs = exclude(width, labels, points, scopes, x)
        trees += count
        tests += checks
        shared[len(common)] += 1
        outcomes.update(map(len, proofs))
        print(
            x,
            count,
            checks,
            len(common),
            *["+".join(map(hex, p)) or "-" for p in ([common] if common else proofs)],
        )
    assert trees == 146409
    print("trees", trees, "distinct rank checks incl full", tests)
    print("common by arity", dict(shared), "all family-scope cases by arity", dict(outcomes))


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    main()
