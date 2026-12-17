"""Explore forced repeated labels of a center on several tight arms."""

import argparse
import json
from collections import Counter
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import decode
from repairs_triple_core import cores
from repairs_triple_data import Bank
from repairs_triple_scan import bits
from scipy import sparse


def budget(b, points):
    if not points:
        return b.q.astype(np.int16)
    p = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in points])
    col = np.array([v for s in b.sites for v in s], dtype=np.int32)
    A = sparse.csr_matrix(
        (np.ones(len(col), np.int32), col, np.cumsum([0] + list(map(len, b.sites)))),
        shape=(len(b.sites), 667),
    )
    q = A @ p[:, :667].T.astype(np.int32) - b.b[:, None]
    require(q.min() >= 0 and q.max() < 128, "projection")
    return q


def low(mask):
    while mask:
        k = mask & -mask
        yield k.bit_length() - 1
        mask ^= k


def study(a):
    b = Bank(a.base)
    q = budget(b, a.points)
    adj = [[] for i in b.sites]
    i, j, r = b.edges.T
    valid = ((q[i] + q[j] == r[:, None]) & ((q[i] == 1) | (q[j] == 1))).any(axis=1)
    edges = b.edges[valid]
    witnesses = cores(a.cycle, b.labels, edges[:, :2])
    for (i, j, r), (c, d) in zip(edges.tolist(), witnesses, strict=True):
        for x, y, z in [(i, j, c), (j, i, d)]:
            active = bits(((q[x] == 1) & (q[y] == r - 1))[None, :])[0]
            if active:
                adj[x].append((y, r, int.from_bytes(z, "little"), active))
    stats = Counter()
    offers = {}
    coverage = 0
    for i, neighbors in enumerate(adj):
        if len(neighbors) < 2:
            continue
        one = [h for h in neighbors if h[1] == 1]
        stats["common"] += 1
        if not one:
            continue
        stats["anchored"] += 1
        for j, r, mask, live in one:
            for k, v, m, other in neighbors:
                if j == k or not live & other or mask & m:
                    continue
                key = live & other
                if key not in offers:
                    offers[key] = [i, j, k, r, v]
                coverage |= key
    print(
        "arms",
        len(edges),
        stats,
        "profiles",
        len(offers),
        "cover",
        coverage.bit_count(),
        flush=True,
    )
    a.out.with_suffix(".json").write_text(json.dumps(list(offers.values())))
    np.savez(a.out.with_suffix(".npz"), q=q, edges=edges, witnesses=witnesses)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("cycle", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("points", nargs="*", type=Path)
    study(cli.parse_args())
