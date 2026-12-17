"""Independently replay Hamming graph separators at tight projection prices."""

import argparse
import json
from collections import Counter
from pathlib import Path

import numpy as np
from construct_records import require


def words(raw, s):
    return sorted(
        {sum(int(v) << (2 * j) for j, v in enumerate(x)) for x in raw[list(s)].T}
    )


def color(u, v):
    x = u ^ v
    y = (x | (x >> 1)) & 0x5555555555555555
    return (y.bit_length() - 1) // 2 if y.bit_count() == 1 else -1


def edges(words):
    return [
        (u, v, c)
        for j, u in enumerate(words)
        for v in words[:j]
        if (c := color(u, v)) >= 0
    ]


def parts(words, edges, mask=0):
    parent = {u: u for u in words}

    def find(u):
        while parent[u] != u:
            parent[u] = parent[parent[u]]
            u = parent[u]
        return u

    for u, v, c in edges:
        if not (mask >> c) & 1:
            parent[find(u)] = find(v)
    groups = {}
    for u in words:
        groups.setdefault(find(u), []).append(u)
    return list(groups.values())


def completions(observed, width, h):
    graph = edges(observed)
    groups = parts(observed, graph)
    if h == 0:
        require(len(groups) == 1, "disconnected")
        return [(observed, graph)]
    require(h == 1 and len(groups) >= 2, "hidden count")
    candidates = None
    for g in sorted(groups, key=len):
        neighbors = {
            u ^ (letter << (2 * j))
            for u in g
            for j in range(width)
            for letter in range(1, 4)
        }
        if candidates is None:
            candidates = neighbors
        else:
            candidates.intersection_update(neighbors)
    return [
        (
            observed + [z],
            graph + [(u, z, c) for u in observed if (c := color(u, z)) >= 0],
        )
        for z in sorted(candidates - set(observed))
    ]


def debit(graphs, mask, sites, floors):
    min_edges = min(len(parts(w, e, mask)) - 1 for w, e in graphs)
    return min_edges - sum(
        int(floors[v]) for j, v in enumerate(sites) if (mask >> j) & 1
    )


def run(a):
    raw = np.load(a.raw)["raw"]
    floors = raw.max(axis=1).astype(int)
    combined = {}
    for f in a.results:
        d = np.load(f)
        cost = d["cost"]
        failures = d["failure"]
        ids = np.flatnonzero(failures.any(axis=1))
        M = d["M"][ids]
        rows = d["out"][ids]
        rhs = d["rhs"][ids]
        responses = failures[ids]
        extras = 0
        misses = Counter()
        for i, p in enumerate(M):
            s = p[1 : p[0] + 1].tolist()
            obs = words(raw, s)
            h = int(rhs[i]) - len(obs) + 1
            g = completions(obs, len(s), h)
            require(len(g) == rows[i, 3] and len(g) > 0, "incomplete enumeration")
            for m in set(map(int, responses[i])) - {0}:
                cols = [v for j, v in enumerate(s) if (m >> j) & 1]
                W = debit(g, m, s, floors)
                bound = int(rhs[i] - floors[s].sum())
                origin = np.flatnonzero(responses[i] == m)
                loss = cost[origin][:, cols].sum(axis=1) - floors[cols].sum()
                if not (loss < W).all():
                    misses[(W, int(loss.max()))] += 1
                if W <= 0 or not (loss < W).any():
                    continue
                gap = cost[:, s].sum(axis=1) - int(rhs[i])
                hit = W * gap + cost[:, cols].sum(axis=1) - floors[cols].sum() < W
                combined[tuple(s), tuple(cols)] = ([s, bound, cols, W], hit)
                extras += 1
        print(f.name, len(ids), extras, len(combined), misses, flush=True)
    records = [v for v in combined.values()]
    hits = np.vstack([b for _, b in records])
    print(
        "full",
        len(records),
        hits.any(axis=0).sum(),
        np.flatnonzero(hits.any(axis=0)),
        flush=True,
    )
    selected = []
    live = hits.copy()
    while live.any():
        i = int(live.sum(axis=1).argmax())
        selected.append(records[i][0])
        live[:, hits[i]] = False
    print("cover", len(selected), selected[:3])
    a.out.with_suffix(".cuts").write_text(json.dumps([r for r, _ in records]))
    a.out.with_suffix(".cover").write_text(json.dumps(selected))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("raw", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("results", type=Path, nargs="+")
    run(cli.parse_args())
