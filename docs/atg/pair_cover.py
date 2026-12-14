"""Fractionally pack bipartite incidence cycle ranks over a disjoint site set.

Rows use the sparse coding from shells.py, with an empty fixed-reference row.
Discovery requires SciPy. Verification recomputes all selected ranks and
checks the half-integral packing exactly with Python integers.
"""

from collections import Counter, defaultdict
from itertools import combinations


def counts(rows, sites, selected=None):
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    assert () in rows and all(type(i) is int and i > 0 for i in sites)
    states = defaultdict(Counter)
    joint = defaultdict(Counter)
    for row in rows:
        entries = sorted(
            (value >> 4, value & 15) for value in row if value >> 4 in sites
        )
        assert len(entries) == len({i for i, _ in entries})
        for i, state in entries:
            assert state in (1, 2, 4, 8)
            states[i][state] += 1
        for (i, a), (j, b) in combinations(entries, 2):
            if selected is None or (i, j) in selected:
                joint[i, j][a, b] += 1
    return states, joint


def rank(left, right, shared):
    """Count independent cycles on the observed state intersections."""
    # State 0 means the reference at each site. A fixed UA supplies (0,0).
    edges = [(0, 0), *shared]
    for a, count in left.items():
        if count > sum(n for (x, _), n in shared.items() if x == a):
            edges.append((a, 0))
    for b, count in right.items():
        if count > sum(n for (_, y), n in shared.items() if y == b):
            edges.append((0, b))
    parents = list(range(18))

    def root(k):
        while parents[k] != k:
            k = parents[k]
        return k

    cycles = 0
    for a, b in edges:
        u, v = root(a), root(9 + b)
        if u == v:
            cycles += 1
        else:
            parents[u] = v
    return cycles


def find(rows, sites):
    """Produce [site i, site j, twice mass] rows. A mass is 1/2 or 1."""
    import numpy as np
    from scipy.optimize import linprog
    from scipy.sparse import csc_matrix

    states, joint = counts(rows, sites)
    edges = []
    for (i, j), table in sorted(joint.items()):
        r = rank(states[i], states[j], table)
        if r:
            edges.append((i, j, r))
    if not edges:
        return []
    ids = {i: k for k, i in enumerate(sorted(states))}
    index = [ids[x] for i, j, _ in edges for x in (i, j)]
    matrix = csc_matrix(
        (np.ones(len(index)), index, range(0, len(index) + 1, 2)),
        shape=(len(ids), len(edges)),
    )
    lp = linprog(
        [-r for _, _, r in edges],
        A_ub=matrix,
        b_ub=np.ones(len(ids)),
        method="highs-ds",
    )
    assert lp.success
    proof = [
        [i, j, round(2 * float(v))]
        for (i, j, _), v in zip(edges, lp.x, strict=True)
        if v > 1e-8
    ]
    verify(rows, sites, proof)
    return proof


def verify(rows, sites, proof):
    selected, load = set(), Counter()
    for i, j, mult in proof:
        assert all(type(v) is int for v in (i, j, mult))
        assert i in sites and j in sites and i < j and mult in (1, 2)
        assert (i, j) not in selected
        selected.add((i, j))
        load[i] += mult
        load[j] += mult
        assert load[i] <= 2 and load[j] <= 2
    states, joint = counts(rows, sites, selected)
    base = sum(map(len, states.values()))
    units = 0
    for i, j, mult in proof:
        r = rank(states[i], states[j], joint[i, j])
        assert r > 0
        units += mult * r
    return base + (units + 1) // 2
