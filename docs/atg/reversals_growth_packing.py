"""Recombine sets of site-543 paths at candidate vectors and test disjointness."""

import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from reversals_growth_paths import prepare, probe, resolve, setup
from stitches_growth_grade import chunks


def clique(graph, target, budget):
    n = len(graph)
    graph = graph.copy()
    np.fill_diagonal(graph, False)
    order = np.argsort(np.sum(graph, axis=1), kind="stable")
    m = [
        int.from_bytes(b, "little")
        for b in np.packbits(graph[order][:, order], axis=1, bitorder="little")
    ]
    fuel = budget

    def search(available, need):
        nonlocal fuel
        fuel -= 1
        if fuel < 0:
            return None
        if need == 0:
            return []
        if available.bit_count() < need:
            return None
        queue = []
        color = 0
        remaining = available
        while remaining:
            color += 1
            rest = remaining
            while rest:
                bit = rest & -rest
                j = bit.bit_length() - 1
                remaining ^= bit
                rest ^= bit
                rest &= ~m[j]
                queue.append((j, color))
        for j, c in reversed(queue):
            if c < need or fuel < 0:
                return None
            sub = search(available & m[j], need - 1)
            if sub is not None:
                return [int(order[j]), *sub]
            available ^= 1 << j
        return None

    ids = search((1 << n) - 1, target)
    if ids:
        require(
            len(set(ids)) == target
            and all(graph[j, k] for j in ids for k in ids if j != k),
            "broken clique",
        )
    return ids, fuel


def nearby(raw, targets, size):
    from itertools import product

    target = raw[542]
    out = []
    dist = np.array(
        [np.sum(raw != raw[:, i, None], axis=0) for i in range(len(target))]
    )
    for u, v in targets:
        same = np.flatnonzero(target == target[u])
        other = np.flatnonzero(target == target[v])
        left = same[np.argsort(dist[u, same], kind="stable")[:size]]
        right = other[np.argsort(dist[v, other], kind="stable")[:size]]
        out.extend((int(i), int(j)) for i, j in product(left, right))
    return np.array(sorted({tuple(sorted(z)) for z in [*targets, *out]}))


def run(a):
    t = monotonic()
    keys, raw, x, targets = setup(a)
    M, W = prepare(keys, raw)
    if a.input:
        floor = np.array([len(set(s)) - 1 for s in raw])
        x = chunks(a.input)[:, :667] + floor
    if a.size:
        targets = nearby(raw, targets, a.size)
    require(
        (raw[542, targets[:, 0]] != raw[542, targets[:, 1]]).all(), "monochromatic path"
    )
    print("targets", len(targets), len(x), flush=True)
    records = {}
    spent = 0
    existing = set()
    if a.skip:
        existing = set(map(int, json.loads(a.skip.read_text())))
    for i, cost in enumerate(x):
        if i in existing:
            continue
        _hist, gaps = probe(a.lib, M, W, cost[None, :], targets, raw)
        pairs = resolve(gaps, targets)[0]
        agents, fuel = clique(pairs, int(cost[542]) + 1, a.budget)
        if fuel < 0:
            spent += 1
        if agents:
            records[i] = targets[agents].tolist()
            a.out.write_text(json.dumps(records))
        print(
            i, int(cost[542]), len(records), fuel, round(monotonic() - t, 1), flush=True
        )
    print("end", len(records), spent, round(monotonic() - t, 1), flush=True)
    a.out.write_text(json.dumps(records))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["prev", "new", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--size", type=int, default=0)
    cli.add_argument("--budget", type=int, default=500)
    cli.add_argument("--input", type=Path)
    cli.add_argument("--skip", type=Path)
    run(cli.parse_args())
