"""Upper bounds on shell packings for the fixed Startmat retained projection.

Components sharing a point at distance r can contribute at most one
unit to layer r. HiGHS merely proposes an integral cover. We
check its witnesses and compare its size with the existing independent set.
The cover is not a construction of a connected realization.
"""

import argparse
from itertools import combinations
from pathlib import Path

import numpy as np
from scipy.optimize import linprog
from scipy.sparse import csc_matrix
from shells import PANEL, indices, near, pack, panel_case


def propose(groups, vertices):
    """Propose as few groups as possible, then check coverage in integers."""
    ids = {v: i for i, v in enumerate(vertices)}
    groups = sorted(groups)
    row, col = zip(*((ids[v], j) for j, g in enumerate(groups) for v in g))
    a = csc_matrix((np.ones(len(row)), (row, col)), shape=(len(ids), len(groups)))
    fit = linprog(
        np.ones(len(groups)),
        A_ub=-a,
        b_ub=-np.ones(len(ids)),
        bounds=(0, 1),
        integrality=1,
        method="highs",
    )
    if fit.x is None:
        raise ValueError(fit.message)
    chosen = [g for g, w in zip(groups, fit.x, strict=True) if w > 0.5]
    assert set().union(*chosen) == set(vertices)
    return chosen


def differences(a, b):
    return [s for s in a.keys() | b.keys() if a.get(s) != b.get(s)]


def step(a, b, site):
    if site in b:
        a[site] = b[site]
    else:
        del a[site]


def midpoints(rows, layer, graph, r):
    """Collect all midpoints between components with gap 2r at r = 1 or 2."""
    owner = layer.owner
    sparse = [{a // 16: a for a in row} for row in rows]
    observed = {row: i for i, row in enumerate(rows)}
    middle = {}
    for i, bins in enumerate(near(rows, 2 * r)):
        for j in indices(bins[-1] & ~layer.members[owner[i]]):
            delta = differences(sparse[i], sparse[j])
            assert len(delta) == 2 * r
            for subset in combinations(delta, r):
                v = sparse[i].copy()
                for site in subset:
                    step(v, sparse[j], site)
                key = tuple(sorted(v.values()))
                witnesses = middle.setdefault(key, {})
                witnesses[owner[i]] = i
                witnesses[owner[j]] = j

    # Collapse equal sets of components while retaining an actual unseen
    # midpoint and one observed distance-r witness in each component.
    groups = {tuple(sorted(w)): (key, w) for key, w in middle.items()}
    contacts = {pair for g in groups for pair in combinations(g, 2)}
    assert contacts == {(a, b) for a in graph for b in graph[a] if a < b}
    contact_sets = len(groups)

    # A singleton clique is always allowed. Produce a witness by following a
    # shortest path toward a different component until the distance to u is r.
    other = next(i for i, v in enumerate(owner) if v != owner[0])
    chosen = propose([*groups, *((u,) for u in graph)], graph)
    for group in chosen:
        if len(group) > 1:
            continue
        (u,) = group
        target = sparse[other if u == owner[0] else 0]
        v = sparse[u].copy()
        for site in differences(v, target):
            step(v, target, site)
            d, i = min(
                (len(differences(v, sparse[j])), j) for j in indices(layer.members[u])
            )
            if d == r:
                groups[group] = (tuple(sorted(v.values())), {u: i})
                break
        else:
            raise ValueError("no point on the requested shell")

    # An explicit vertex at distance r in each of two components proves
    # both minima equal r, since different components are at least 2r apart.
    for group in chosen:
        key, witnesses = groups[group]
        assert key not in observed
        candidate = {a // 16: a for a in key}
        assert len(candidate) == len(key)
        for u in group:
            i = witnesses[u]
            assert owner[i] == u and len(differences(candidate, sparse[i])) == r
    return chosen, len(middle), contact_sets


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--panel", type=Path, default=PANEL)
    args = parser.parse_args()
    _, _, full, excluded = panel_case(args.panel / "startmat")
    rows = sorted({tuple(a for a in x if a // 16 not in excluded) for x in full})
    print(
        "radius components contacts packed cover gap method shared_midpoints distinct_contact_sets"
    )
    for r, (layer, picks) in enumerate(pack(rows, 12), 1):
        graph = layer.graph()
        selected = set(picks)
        assert len(selected) == len(picks) and all(
            not graph[v] & selected for v in picks
        )
        pairs = [(a, b) for a in graph for b in graph[a] if a < b]
        if r <= 2:
            cover, nmid, nsets = midpoints(rows, layer, graph, r)
            method = "midpoints"
        else:
            # At larger radii just use pairs that are known to touch.
            # An upper bound larger than the packing is inconclusive.
            cover = propose(pairs + [(u,) for u in graph], graph)
            assert all(len(g) == 1 or g[1] in graph[g[0]] for g in cover)
            method = "pairs"
            nmid = nsets = "-"
        assert all(len(selected.intersection(g)) <= 1 for g in cover)
        print(
            r,
            len(graph),
            len(pairs),
            len(selected),
            len(cover),
            len(cover) - len(selected),
            method,
            nmid,
            nsets,
        )


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    main()
