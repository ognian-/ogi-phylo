"""Pack nearby contrasting paths at all sites with decreased budget."""

import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from reversals_growth_packing import clique
from reversals_growth_paths import prepare, probe, resolve, setup
from stitches_growth_grade import chunks


def short(raw, dist, j, k):
    targets = set()
    for u in range(len(dist)):
        others = np.flatnonzero(raw[j] != raw[j, u])
        near = others[np.argsort(dist[u, others], kind="stable")[:k]]
        targets.update((min(u, v), max(u, v)) for v in near)
    return np.array(sorted(targets), np.int32)


def run(a):
    t = monotonic()
    keys, raw, _, _ = setup(a)
    M, W = prepare(keys, raw)
    floor = np.array([len(set(s)) - 1 for s in raw])
    x = chunks(a.input)[:, :667] + floor
    anchor = np.loadtxt(a.anchor, dtype=int) + floor
    dist = np.array([np.sum(raw != raw[:, i, None], axis=0) for i in range(298)])
    records = {}
    spent = 0
    tested = 0
    existing = set()
    for p in a.skip:
        existing.update(map(int, json.loads(p.read_bytes())))
    panels = {}
    for i, cost in enumerate(x):
        if i in existing:
            continue
        targets = np.flatnonzero(cost < anchor)
        for j in sorted(map(int, targets), key=lambda j: cost[j]):
            if j not in panels:
                panels[j] = short(raw, dist, j, a.size)
            pairs = panels[j]
            _, gaps = probe(a.lib, M, W, cost[None, :], pairs, raw)
            adj = resolve(gaps, pairs)[0]
            agents, fuel = clique(adj, int(cost[j]) + 1, a.budget)
            tested += 1
            if fuel < 0:
                spent += 1
            if agents:
                records[i] = [j, pairs[agents].tolist()]
                a.out.write_text(json.dumps(records))
                break
        print(
            i,
            targets.tolist(),
            len(records),
            records[i][0] if i in records else None,
            round(monotonic() - t, 1),
            flush=True,
        )
    print("end", len(records), spent, tested, round(monotonic() - t, 1), flush=True)
    a.out.write_text(json.dumps(records))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["prev", "new", "lib", "input", "anchor", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--size", type=int, default=2)
    cli.add_argument("--budget", type=int, default=1000)
    cli.add_argument("--skip", type=Path, nargs="*", default=[])
    run(cli.parse_args())
