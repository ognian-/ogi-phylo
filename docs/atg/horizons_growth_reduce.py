"""Trim a pack transcript to the earlier class merges it actually uses."""

import json
from argparse import ArgumentParser
from collections import defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require


def directions(raw, p, a, b, u, v):
    # A direct witness is usually available. Prefer one already valid in
    # the initial partitions by searching prefix zero first.
    sites = np.flatnonzero(p[:, a] == p[:, b])
    if not len(sites):
        return
    first = sites[raw[sites, a] != raw[sites, u]]
    direct = first[p[first, u] == p[first, v]]
    if len(direct):
        return [[int(direct[0]), v]]
    prev = {u: None}
    queue = [u]
    for x in queue:
        free = sites[raw[sites, a] != raw[sites, x]]
        match = p[free] == p[free, x, None]
        for j, y in zip(*np.nonzero(match)):
            y = int(y)
            if y in prev:
                continue
            prev[y] = int(free[j]), x
            if y == v:
                trail = []
                while y != u:
                    s, parent = prev[y]
                    trail.append([s, y])
                    y = parent
                return trail[::-1]
            queue.append(y)


def reduction(raw, initial, trace):
    require(
        trace and not trace[-1]["merge"] and all(row["merge"] for row in trace[:-1]),
        "transcript",
    )
    forest = defaultdict(list)
    for i, step in enumerate(trace[:-1]):
        s = step["site"]
        a, b = step["paths"][-1]
        x, y = map(int, initial[s, [a, b]])
        forest[s, x].append((y, i))
        forest[s, y].append((x, i))

    @lru_cache(None)
    def path(s, x, y):
        if x == y:
            return ()
        prev = {x: ()}
        queue = [x]
        for a in queue:
            for b, i in forest[s, a]:
                if b in prev:
                    continue
                prev[b] = (*prev[a], i)
                if b == y:
                    return prev[b]
                queue.append(b)
        return (len(trace),)

    @lru_cache(12)
    def state(u):
        if not u:
            return initial
        p = initial.copy()
        for row in trace[:u]:
            s = row["site"]
            a, b = row["paths"][-1]
            p[s, p[s] == p[s, b]] = p[s, a]
        return p

    pending = [len(trace) - 1]
    result = {}
    while pending:
        t = pending.pop()
        if t in result:
            continue
        row = trace[t]
        s = row["site"]
        p = state(t)
        deps = set()

        def equal(s, u, v, t=t, deps=deps):
            used = path(s, int(initial[s, u]), int(initial[s, v]))
            require(all(i < t for i in used), "future equality")
            deps.update(used)

        def signature(e, p=p, s=s):
            return sorted(map(int, p[s, e]))

        links = []
        for (src, dst), link in zip(
            combinations(row["paths"], 2), row["links"], strict=True
        ):
            a, b, u, v = link
            if signature(src) != signature([a, b]):
                src, dst = dst, src
            for source, chosen in [(src, [a, b]), (dst, [u, v])]:
                require(signature(source) == signature(chosen), "substitution")
                if p[s, source[0]] != p[s, chosen[0]]:
                    chosen.reverse()
                for x, y in zip(source, chosen):
                    equal(s, x, y)
            trail = directions(raw, initial, a, b, u, v)
            if not trail:
                trail = directions(raw, p, a, b, u, v)
            require(trail, "unproven link")
            x = u
            for j, y in trail:
                equal(j, a, b)
                equal(j, x, y)
                x = y
            links.append([*link, trail])
        pending.extend(sorted(deps))
        result[t] = {**row, "links": links}
    return [result[i] for i in sorted(result)]


def run(a):
    t = monotonic()
    d = np.load(a.data)
    raw = d["raw"]
    history = d["p"]
    ids = d["ids"]
    allrows = {}
    for i, k in enumerate(ids):
        files = [p.with_suffix(f".{k}.json") for p in a.source]
        for path in files:
            if not path.exists():
                continue
            trace = json.loads(path.read_bytes())
            if not trace or trace[-1]["merge"]:
                continue
            result = reduction(raw, history[i], trace)
            print(
                k,
                len(trace),
                len(result),
                len(json.dumps(result)),
                round(monotonic() - t, 2),
                flush=True,
            )
            if str(k) not in allrows or len(allrows[str(k)]) > len(result):
                allrows[str(k)] = result
            a.out.write_text(json.dumps(allrows, separators=(",", ":")) + "\n")
    print("end", len(allrows), sum(map(len, allrows.values())), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ["data", "out"]:
        cli.add_argument(k, type=Path)
    cli.add_argument("source", type=Path, nargs="+")
    run(cli.parse_args())
