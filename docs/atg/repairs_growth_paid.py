"""Price full bipartite nullity on all active operands, including fresh signatures."""

import argparse
import json
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from construct_records_bank import decode
from cursors_branch_price import price
from cursors_dual_reprice import clean_rows, pack
from repairs_growth_check import panel
from turns_branch import load


def parse(row):
    if len(row) == 7:
        _, _, _, p, q, u, v = row
        return [(tuple(u), p), (tuple(v), q)]
    return [(tuple(u), p) for u, p in zip(row[0], row[1], strict=True)]


def sample(live, n=61):
    require(len(live) > 0, "no survivors")
    if len(live) <= n:
        return live
    closest = np.full(len(live), np.inf)
    out = [0]
    for _ in range(1, n):
        delta = abs(live[:, :667] - live[out[-1], :667]).sum(axis=1)
        closest = np.minimum(closest, delta)
        closest[out] = -1
        out.append(np.argmax(closest))
    return live[out]


def run(a):
    t = monotonic()
    b, d = load(a.prefix)
    x = d["x"]
    raw = np.load(a.raw)["raw"]
    pts, _, _ = panel(a.root)
    keep = np.array(json.loads(a.prefix.with_suffix(".hits").read_text())) == 0
    live = pts[keep]
    if a.points:
        live = np.vstack(
            [live, *(decode(z.read_bytes(), b"POINTS2") for z in a.points)]
        )
    train = sample(live)
    labels = json.loads(a.prefix.with_suffix(".extra").read_text())
    paid = set(d["active"][d["y"] > 1.0e-9])
    stems = {}
    prior = len(b.rhs) - len(labels)
    for i in sorted(paid):
        if i >= prior:
            for sites, charge in parse(labels[i - prior]):
                stems[sites] = max(stems.get(sites, 0), charge)
    del labels
    clean = clean_rows(b, a.extent)
    for j in sorted(paid.intersection(clean)):
        s = tuple(map(int, b.rows[j].indices))
        stems[s] = int(b.rhs[j])
    for f in a.menus or []:
        for r in json.loads(f.read_text()):
            for u, p in parse(r):
                stems[u] = max(stems.get(u, 0), p)
    order = list(stems)
    prefix = incidence(order, 667)
    pivots = len(order)
    pp = np.array([stems[k] for k in order])
    delta = prefix @ train[:, :667].T - pp[:, None]
    lp = prefix @ x[:667] - pp
    slack = b.rows[clean] @ x - b.rhs[clean]
    ids = clean[slack <= a.window]
    suffix = b.rows[ids] @ train.T - b.rhs[ids, None]
    q = np.zeros((pivots, 65), dtype=np.int32)
    for i, k in enumerate(order):
        q[i, : len(k) + 1] = [len(k), *k]
    M = np.vstack([q, pack(b.rows, ids)])
    y = np.r_[lp, slack[slack <= a.window]]
    costs = np.r_[pp, b.rhs[ids]]
    H = np.full((len(M), 61), 1000, dtype=np.int16)
    require(
        min(delta.min(), suffix.min()) >= 0 and max(delta.max(), suffix.max()) < 32000,
        "scaled charges",
    )
    H[:pivots, : len(train)] = delta
    H[pivots:, : len(train)] = suffix
    print("start", pivots, len(M), len(train), round(monotonic() - t, 2), flush=True)
    hits, stats = price(a.lib, raw, M, H, y, pivots, True, a.cap)
    print("hit", len(hits), stats.tolist(), round(monotonic() - t, 2), flush=True)
    require(len(hits) < a.cap, "overflow")
    i, j, r = hits[:, :3].T
    wins = r[:, None] > H[i].astype(np.int32) + H[j]
    lp = r - y[i] - y[j]
    caps = np.flatnonzero(wins.any(axis=1)).tolist()
    tags = sorted(set(caps) | set(np.argsort(-lp, kind="stable")[: a.limit].tolist()))

    def operand(k):
        return M[k, 1 : M[k, 0] + 1].tolist()

    rec = [
        [
            -1 - int(i[k]),
            -1 - int(j[k]),
            int(r[k]),
            int(costs[i[k]]),
            int(costs[j[k]]),
            operand(i[k]),
            operand(j[k]),
        ]
        for k in tags
    ]
    print(
        "replay",
        len(rec),
        len(caps),
        int(wins.any(axis=0).sum()),
        lp.max(initial=0),
        flush=True,
    )
    a.out.with_suffix(".extra").write_text(json.dumps(rec))
    np.savez(
        a.out.with_suffix(".npz"),
        train=train,
        hits=hits,
        slack=y,
        stats=stats,
        ids=ids,
        stems=q,
        charges=costs,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["root", "prefix", "raw", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--window", type=float, default=2.1)
    cli.add_argument("--limit", type=int, default=6000)
    cli.add_argument("--cap", type=int, default=4000000)
    cli.add_argument("--points", nargs="+", type=Path)
    cli.add_argument("--menus", nargs="+", type=Path)
    cli.add_argument("--extent", type=int, default=876707)
    run(cli.parse_args())
