"""Recombine separated paths at a common site after removing duplicate conflicts."""

import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from reversals_growth_multisite import short
from reversals_growth_packing import clique, nearby
from reversals_growth_paths import prepare, probe, resolve, setup
from stitches_growth_grade import chunks


def dominators(graph):
    # Nonadjacent v with N(v) subset N(u) can be replaced by u in any clique.
    g = np.array(graph, copy=True)
    np.fill_diagonal(g, False)
    rows = [
        int.from_bytes(b, "little") for b in np.packbits(g, axis=1, bitorder="little")
    ]
    order = sorted(range(len(rows)), key=lambda i: -rows[i].bit_count())
    selected = []
    for i in order:
        if not any((rows[i] & ~rows[j]) == 0 for j in selected):
            selected.append(i)
    return np.array(sorted(selected))


def run(a):
    t = monotonic()
    keys, raw, _, targets = setup(a)
    M, W = prepare(keys, raw)
    floor = np.array([len(set(s)) - 1 for s in raw])
    x = chunks(a.input)[:, :667] + floor
    dist = np.array([np.sum(raw != raw[:, i, None], axis=0) for i in range(298)])
    records = {}
    spent = 0
    existing = set()
    for p in a.skip:
        existing.update(map(int, json.loads(p.read_bytes())))
    pairs = short(raw, dist, a.site, a.size)
    if a.site == 542:
        pairs = np.unique(np.vstack([nearby(raw, targets, 7), pairs]), axis=0)
    require((raw[a.site, pairs[:, 0]] != raw[a.site, pairs[:, 1]]).all(), "contrast")
    print("pairs", len(pairs), flush=True)
    for i, cost in enumerate(x):
        if i in existing:
            continue
        _, gaps = probe(a.lib, M, W, cost[None, :], pairs, raw)
        adj = resolve(gaps, pairs)[0]
        ids = dominators(adj)
        agents, fuel = clique(adj[ids][:, ids], int(cost[a.site]) + 1, a.budget)
        if fuel < 0:
            spent += 1
        if agents:
            records[i] = [a.site, pairs[ids[agents]].tolist()]
            a.out.write_text(json.dumps(records))
        print(i, len(ids), len(records), fuel, round(monotonic() - t, 1), flush=True)
    print("end", len(records), spent, round(monotonic() - t, 1), flush=True)
    a.out.write_text(json.dumps(records))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["prev", "new", "lib", "input", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--size", type=int, default=5)
    cli.add_argument("--site", type=int, default=542)
    cli.add_argument("--budget", type=int, default=30000)
    cli.add_argument("--skip", type=Path, nargs="*", default=[])
    run(cli.parse_args())
