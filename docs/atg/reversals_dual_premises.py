"""Reproduce the E3 challengers and restrict path propagation to verified unit projections."""

import json
import os
from pathlib import Path
from types import SimpleNamespace

import numpy as np
from active_parity_project import incidence
from futures_branch_roster import read_layer
from futures_dual_prices import Bank
from reversals_dual_bridge import build
from reversals_dual_merge import propagate
from reversals_dual_paths import paths
from reversals_dual_verify import extract
from stitches_branch import output


def context(keys):
    return SimpleNamespace(
        B=np.array(list(keys.values())),
        sites=np.array([v for k in keys for v in k], np.uint16),
        offsets=np.cumsum([0] + [len(k) for k in keys], dtype=np.int32),
    )


def targets(f, z):
    root = f / "branch"
    x = read_layer(root, "d3")[[52, 223, 229]]
    output(z / "t.points", x)
    bank = Bank(z / "cache.npz")
    q = np.stack([bank.slacks(v[:667]) for v in x])
    np.savez(z / "target.npz", q=q, X=x[:, :667], idx=np.flatnonzero((q == 0).any(0)))
    return x[:, :667]


def resolve(z, b, raw, x, q, i, tag, sample=500):
    p, log = paths(raw, b, q, z / "paths.so")
    caps = x + raw.max(1) + 1
    for j in np.flatnonzero(x == 0):
        for v in np.unique(raw[j]):
            ids = np.flatnonzero(raw[j] == v)
            p[j, ids] = ids[0]
    active = np.flatnonzero(q == 0).astype(np.int32)
    bridge, _st = build(b, raw, p, caps, active, z / "bridge.so")
    rng = np.random.default_rng(4242)
    seed_rows = rng.permutation(active)[:sample]
    trace = []
    for stage in range(12):
        size = np.array([len(np.unique(v)) for v in p])
        known = np.flatnonzero((caps == size) & (size > 1))
        short = np.flatnonzero(caps > size)
        print(
            tag,
            i,
            stage,
            "complete",
            len(known),
            "short",
            short.tolist(),
            "log",
            len(log),
            len(bridge),
            "tight",
            len(active),
            flush=True,
        )
        if len(short):
            break
        ids = np.r_[-known - 1, seed_rows].astype(np.int32)
        stats, updates = propagate(b, raw, p, caps, ids, z / "merge.so")
        trace.append(
            {"stats": stats.tolist(), "updates": updates.tolist(), "ids": ids.tolist()}
        )
        bad = stats[(stats[:, 5] > 0) & (stats[:, 6] == 0)]
        if len(bad):
            print("HIT", i, stage, bad.tolist(), flush=True)
            break
        if len(updates) == 0:
            break
        for s, a, c in updates:
            p[s, p[s] == a] = c
    np.savez(z / f"{tag}{i}.npz", p=p, log=log, bridge=bridge, caps=caps, active=active)
    (z / f"{tag}{i}.json").write_text(json.dumps(trace))


def run(z, w, f):
    X = targets(f, z)
    raw = np.ascontiguousarray(np.load(w / "dual/base.npz")["raw"], dtype=np.uint8)
    keys = extract(
        [f / "split/final", f / "branch/fiberproof", f / "branch/fiberproof2"]
    )
    (z / "premises").write_text(json.dumps(list(keys.items())))
    b = context(keys)
    q = incidence(list(keys), 667) @ X.T - b.B[:, None]
    print("joined", len(keys), "deficits", np.sum(q < 0, axis=0), flush=True)
    for i, x in enumerate(X):
        resolve(z, b, raw, x, q[:, i], i, "prem")


if __name__ == "__main__":
    run(Path(os.environ["Z"]), Path(os.environ["W"]), Path(os.environ["F"]))
