"""Focused exact edits of near-tight operands on the hardest remaining assignments."""

import json
import time

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from construct_records_bank import decode
from repairs_dual_build import informative
from stitches_dual_basis import anchors, cli, edits, prices_checked
from stitches_dual_scan import pair, records


def generate(a, x, raw):
    f = a.folder
    keys, B, _origins, v, _e, _t = anchors(f)
    M = incidence(keys, 667)
    delta = M @ x.T - B[:, None]
    M @ v - B
    tight = np.flatnonzero(delta.min(1) <= 1)
    remove = np.flatnonzero((x - v).max(0) > 0).tolist()
    add = np.flatnonzero((x - v).min(0) < 0).tolist()
    print(
        "signed",
        remove,
        add,
        "near",
        len(tight),
        "costs",
        np.bincount(delta.min(1)).tolist(),
        flush=True,
    )
    groups = sorted(k for k in (keys[j] for j in tight) if set(k) & set(remove))
    all_sites = informative(raw)
    pool = {keys[j] for j in tight}
    for k in groups:
        pool.update(v for v in edits(k, remove, add, all_sites, a.mode) if len(v) >= 2)
    q = sorted(pool)
    if len(q) > a.limit:
        q = [
            q[i]
            for i in sorted(
                np.random.default_rng(539).choice(len(q), a.limit, replace=False)
            )
        ]
    charge, _stats = prices_checked(
        a, raw, q, dict(zip(keys, B.tolist(), strict=True)), time.process_time()
    )
    return q, charge


def run(a):
    t = time.process_time()
    f = a.folder
    raw = np.load(a.cursors / "dual/base.npz")["raw"]
    x = np.vstack([decode(p.read_bytes(), b"POINTS2") for p in a.points])[:, :667]
    v = np.loadtxt(a.repairs / "signal/site629.txt", dtype=np.int64)
    if a.generate:
        keys, B = generate(a, x, raw)
        save(
            f / (a.name + ".prices"),
            [[k, int(d)] for k, d in zip(keys, B, strict=True)],
        )
    else:
        keys, B, *_ = anchors(f)
    for tag in a.banks:
        if (f / (tag + ".prices")).exists():
            pairs = json.loads((f / (tag + ".prices")).read_bytes())
            labels = [k for k, d in pairs]
            ds = np.array([d for k, d in pairs])
        else:
            labels = json.loads((f / (tag + ".keys")).read_bytes())
            ds = np.load(f / (tag + ".npz"))["B"]
        keys.extend(map(tuple, labels))
        B = np.r_[B, ds]
    known = {}
    for k, b in zip(keys, B, strict=True):
        if b > 0:
            known[k] = max(int(b), known.get(k, 0))
    keys = sorted(known)
    M = incidence(keys, 667)
    B = np.array([known[k] for k in keys])
    delta = M @ x.T - B[:, None]
    valid = np.flatnonzero(delta.min(1) < 0)
    if len(valid):
        save(f / (a.name + ".single"), [[keys[j], int(B[j])] for j in valid])
        print("singleton", len(valid), flush=True)
    candidates = np.flatnonzero((delta.min(1) >= 0) & (delta.min(1) <= a.cap))
    rng = np.random.default_rng(1951)
    roots = M @ v - B
    order = np.lexsort(
        (
            rng.random(len(candidates)),
            -np.minimum(4, roots[candidates]),
            delta[candidates].min(1),
        )
    )
    keep = candidates[order[: a.sample]]
    keys = [keys[j] for j in keep]
    B = B[keep]
    q = delta[keep]
    left = min(int(np.sum(q.min(1) <= a.left)), a.left_limit)
    print(
        "eligible",
        len(candidates),
        "panel",
        len(keep),
        left,
        "hist",
        np.bincount(q.min(1)).tolist(),
        "dist",
        np.bincount(roots[keep]).tolist(),
        time.process_time() - t,
        flush=True,
    )
    save(f / (a.name + ".support"), keys)
    edges, stats = pair(f / "pairs.so", raw, keys, q, left, 1)
    np.savez(f / (a.name + ".edges.npz"), edges=edges, B=B, q=q)
    covered = (q[edges[:, 0]] + q[edges[:, 1]]) < edges[:, 2, None]
    winners = {}
    for j, k in enumerate(np.packbits(covered, axis=1)):
        mask = k.tobytes()
        if mask not in winners:
            winners[mask] = j
    ids = list(winners.values())
    chosen = edges[ids]
    save(f / (a.name + ".json"), records(chosen, keys, B))
    s = {
        "n": len(keys),
        "pairs": stats.tolist(),
        "patterns": len(chosen),
        "covered": int(covered.any(0).sum()),
        "cpu": time.process_time() - t,
    }
    print(s, flush=True)
    save(f / (a.name + ".info"), s)


if __name__ == "__main__":
    from pathlib import Path

    p = cli()
    p.add_argument("points", nargs="+", type=Path)
    p.add_argument("--banks", nargs="*", default=[])
    p.add_argument("--generate", action="store_true")
    p.add_argument("--limit", type=int, default=80000)
    p.add_argument("--mode", choices=["signed", "deep"], default="signed")
    p.add_argument("--cap", type=int, default=1)
    p.add_argument("--left", type=int, default=0)
    p.add_argument("--left-limit", type=int, default=5000)
    p.add_argument("--sample", type=int, default=8000)
    run(p.parse_args())
