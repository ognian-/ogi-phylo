"""Reconstruct six path-separation certificates directly from the raw tight words."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np

from repairs_signal import W, require
from reversals_signal_quartet import QUADS

REQUESTS = [
    [[5, 56, 0], [0, 590, 2]],
    [[162, 590, 81], [162, 155, 81], [281, 155, 44]],
    [[162, 590, 12], [162, 494, 12]],
]


def witness(rows, raw, cost, s, a, b):
    prev = {a: None}
    queue = [a]
    supports = []
    if cost[s] == raw[s].max():
        supports.append([s])
    for key, rhs in rows:
        if s not in key:
            continue
        if rhs + raw[key].max(1).sum() == cost[key].sum():
            supports.append(key)
    vals = [raw[k] for k in supports]
    for u in queue:
        for i, col in enumerate(vals):
            for v in np.flatnonzero((col == col[:, u, None]).all(0)).tolist():
                if v in prev:
                    continue
                prev[v] = (u, i)
                if v == b:
                    path = []
                    while v != a:
                        t, j = prev[v]
                        path.append([t, supports[j], v])
                        v = t
                    return path[::-1]
                queue.append(v)
    raise RuntimeError(f"no linkage {s} {a} {b}")


def run(root):
    raw = np.load(root.parent / W / "dual/base.npz")["raw"]
    x = np.loadtxt(root / "dual/t.points", skiprows=1, dtype=int)[:, :667]
    rows = json.loads((root / "dual/premises").read_text())
    out = []
    for i, qs in enumerate(QUADS):
        cost = x[i] + raw.max(1)
        require(cost.sum() == 628, "price")
        for q, (u, s, v) in enumerate(REQUESTS[i]):
            a, b, _, _ = qs[q if i else 0]
            require(raw[s, a] != raw[s, u], "heterochromatic")
            left = witness(rows, raw, cost, s, a, b)
            right = witness(rows, raw, cost, s, u, v)
            out.append({"target": i, "site": s, "left": left, "right": right})
    return out


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    print(json.dumps(run(cli.parse_args().archive.resolve())))
