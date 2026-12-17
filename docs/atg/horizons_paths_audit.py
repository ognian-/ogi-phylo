"""Recompute unmasked and masked implications and their inclusion-minimality in Python."""

import argparse
import time
from collections import Counter
from functools import cache, lru_cache
from itertools import combinations
from pathlib import Path

from horizons_paths import layer_points, read, records, require
from reach_records import columns, data
from reversals_dual_verify import find, join


def raw_sets(raw):
    @lru_cache(maxsize=16384)
    def links(k):
        rep = {}
        groups = []
        for i, word in enumerate(zip(*(raw[s] for s in k), strict=True)):
            j = rep.setdefault(word, i)
            if j != i:
                groups.append((j, i))
        return groups

    return links


def separate(raw, links, sets, paths, edges):
    tips = len(raw[0])
    rows = {}
    for k in sets:
        group = links(k)
        for s in k:
            if s not in rows:
                rows[s] = list(range(tips))
            row = rows[s]
            for a, b in group:
                if row[a] != row[b]:
                    join(row, a, b)

    @cache
    def away(i):
        a, b = paths[i]
        p = list(range(tips))
        for s, cls in rows.items():
            color = raw[s][a]
            if raw[s][b] != color or find(cls, a) != find(cls, b):
                continue
            for u, v in enumerate(cls):
                if u != v and raw[s][u] != color and p[u] != p[v]:
                    join(p, u, v)
        return [find(p, i) for i in range(tips)]

    for i, j in edges:
        a, b = paths[i]
        c, d = paths[j]
        if away(i)[c] != away(i)[d] and away(j)[a] != away(j)[b]:
            return False
    return True


def check(raw, table, links, row, minimal=True):
    paths = row["paths"]
    site = row["site"]
    k = len(paths)
    need = k - len(set(raw[site])) + 1
    require(k and need >= 1 and len({u for p in paths for u in p}) == 2 * k, "capacity")
    require(
        all(
            0 <= a < len(raw[0])
            and 0 <= b < len(raw[0])
            and raw[site][a] != raw[site][b]
            for a, b in paths
        ),
        "path",
    )
    sets = [table[s] for s in row["supports"]] + [((s,), 0) for s in row["single"]]
    masks = row.get("masks", [(1 << k) - 1] * len(sets))
    require(len(masks) == len(sets) and all(0 < m < 1 << k for m in masks), "masks")
    rhs = need
    terms = Counter([site])
    for (sites, debit), m in zip(sets, masks, strict=True):
        mult = min(need, m.bit_count())
        rhs += debit * mult
        for s in sites:
            terms[s] += mult
    require(
        row["rhs"] == rhs and row["terms"] == [list(t) for t in sorted(terms.items())],
        "prices",
    )
    checks = {}
    edges = list(combinations(range(k), 2))
    for i, j in edges:
        active = tuple(
            sites
            for (sites, _), mask in zip(sets, masks, strict=True)
            if mask & ((1 << i) | (1 << j))
        )
        checks.setdefault(active, []).append((i, j))
    for active, subset in checks.items():
        require(separate(raw, links, active, paths, subset), "unproved separation")
    if minimal:
        for i in range(len(sets)):
            smaller = [v for j, (v, _) in enumerate(sets) if j != i]
            require(
                not separate(raw, links, smaller, paths, edges), "redundant premise"
            )
    return len(checks), len(edges), sum(min(need, m.bit_count()) for m in masks)


def audit(root, menu, anchor):
    t = time.process_time()
    src = root / "branch/issued"
    x = layer_points(root, anchor)
    r, _ = records(src)
    table = {i: (sites, b) for _, i, sites, b in r}
    raw = columns(*data(src / "source.pb"))
    trace = raw_sets(raw)
    output = []
    for q in read(menu):
        d = check(raw, table, trace, q, "masks" not in q)
        if q["layer"]:
            target = x[q["layer"], q["id"]]
            require(sum(target[i] * c for i, c in q["terms"]) < q["rhs"], "target")
        output.append(d)
    print(
        menu.name,
        len(output),
        [sum(col) for col in zip(*output, strict=True)],
        round(time.process_time() - t, 3),
        flush=True,
    )


if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__)
    a.add_argument("prior", type=Path)
    a.add_argument("anchor", type=Path)
    a.add_argument("menus", nargs="+", type=Path)
    opts = a.parse_args()
    for path in opts.menus:
        audit(opts.prior, path, opts.anchor)
