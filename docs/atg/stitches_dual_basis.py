"""Generate adaptive site substitutions on historically tight pair and triple operands."""

import argparse
import itertools
import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from construct_records_bank import decode
from cursors_growth_pairs import prices
from foundry_face import require
from repairs_dual_build import informative
from repairs_dual_exchange import labels
from repairs_triple_data import ingredients


def archive(root, folder):
    rows = json.loads((root / "branch/cross.extra").read_bytes())
    # Only use previous bonus values for selecting contexts. All offers are recertified.
    keys, B, e, t = ingredients([z[:3] if len(z) == 4 else z for z in rows])
    v = np.loadtxt(root / "signal/site629.txt", dtype=np.int64)
    x = decode((root / "branch/cross.points").read_bytes(), b"POINTS2")[:, :667]
    require(len(x) == 12 and np.all(x.sum(1) == 253) and v.sum() == 254, "score frame")
    save(folder / "anchors.json", keys)
    np.savez(folder / "anchors.npz", B=B, p=x, v=v, e=e, t=t)


def anchors(folder):
    keys = list(map(tuple, json.loads((folder / "anchors.json").read_bytes())))
    d = np.load(folder / "anchors.npz")
    return keys, d["B"], d["p"], d["v"], d["e"], d["t"]


def choose(keys, B, x, v, terms, minimum):
    M = incidence(keys, x.shape[1])
    s = M @ x.T - B[:, None]
    p = M @ v - B
    g = sum(s[i] for i in terms[:, :-1].T) - terms[:, -1, None]
    q = sum(p[i] for i in terms[:, :-1].T) - terms[:, -1]
    require(g.min() >= 0 and q.min() >= 0, "premises")
    ix = (g.min(axis=1) <= 0) & (q >= minimum)
    return terms[ix, :-1]


def edits(k, remove, add, all_sites, mode):
    sites = set(k)
    yield k
    for v in [None, *k]:
        fixed = sites - {v}
        if v is not None:
            yield tuple(sorted(fixed))
        if len(fixed) >= 32:
            continue
        targets = all_sites if mode == "deep" and v in remove else add
        for j in targets:
            if j not in sites:
                yield tuple(sorted((*fixed, j)))
        if len(fixed) < 31 and v in remove:
            for i, j in itertools.combinations(sorted(set(add) - sites), 2):
                yield tuple(sorted((*fixed, i, j)))


def prices_checked(a, raw, keys, known, t):
    todo = sorted(set(keys) - set(known))
    total = np.zeros(5, np.int64)
    for lo in range(0, len(todo), 5000):
        group = todo[lo : lo + 5000]
        _M, _, _, charge, stats = prices(
            a.cursors / "growth", raw, group, raw.max(1).astype(int)
        )
        known.update(zip(group, map(int, charge), strict=True))
        total += stats
        if lo % 40000 == 0:
            print(
                "price",
                len(todo),
                lo,
                total.tolist(),
                time.process_time() - t,
                flush=True,
            )
    return np.array([known[k] for k in keys], np.int64), total


def save_inputs(a, raw, allkeys, B, neighbors, roots, total, t):
    x = (
        anchors(a.folder)[2]
        if a.points is None
        else decode(a.points.read_bytes(), b"POINTS2")[:, :667]
    )
    M = incidence(allkeys, 667)
    slack = M @ x.T - B[:, None]
    live = np.flatnonzero((slack.min(1) <= 5) & (B > 0))
    lut = np.full(len(B), -1)
    lut[live] = np.arange(len(live))
    keys = [allkeys[i] for i in live]
    neighbors = [
        np.array(sorted({int(lut[i]) for i in r if lut[i] >= 0}), int)
        for r in neighbors
    ]
    indptr = np.cumsum([0] + [len(r) for r in neighbors])
    adj = np.concatenate(neighbors)
    labels_all = labels(raw, keys)
    save(a.folder / (a.name + ".keys"), keys)
    np.savez(
        a.folder / (a.name + ".npz"),
        B=B[live],
        labels=labels_all,
        q=slack[live],
        adj=adj,
        indptr=indptr,
        roots=roots,
    )
    stats = {
        "groups": len(neighbors),
        "roots": len(roots),
        "generated": len(allkeys),
        "live": len(live),
        "negative": int((slack[live].min(1) < 0).sum()),
        "slacks": np.bincount(np.maximum(0, slack[live].min(1))).tolist(),
        "work": total.tolist(),
        "cpu": time.process_time() - t,
    }
    save(a.folder / (a.name + ".info"), stats)
    print(stats, flush=True)


def run(a):
    t = time.process_time()
    if a.initialize:
        archive(a.repairs, a.folder)
    keys, B, x, v, e, tr = anchors(a.folder)
    raw = np.load(a.cursors / "dual/base.npz")["raw"]
    remove = np.flatnonzero((x - v).min(0) > 0).tolist()
    add = np.flatnonzero((x - v).max(0) < 0).tolist()
    if a.points is not None:
        x = decode(a.points.read_bytes(), b"POINTS2")[:, :667]
        remove = np.flatnonzero((x - v).max(0) > 0).tolist()
        add = np.flatnonzero((x - v).min(0) < 0).tolist()
    all_sites = informative(raw)
    terms = choose(keys, B, x, v, e if a.pairs else tr, a.minimum)
    order, idx = np.unique(terms.ravel(), return_inverse=True)
    roots = idx.reshape(terms.shape)
    allkeys = {}
    print("context", len(order), len(terms), "drop", remove, "join", add, flush=True)
    neighborhoods = []
    for i in order:
        indices = sorted(
            {
                allkeys.setdefault(k, len(allkeys))
                for k in edits(keys[i], remove, add, all_sites, a.mode)
                if len(k) >= 2
            }
        )
        neighborhoods.append(indices)
    known = dict(zip(keys, B.tolist(), strict=True))
    allkeys = list(allkeys)
    print("width", len(allkeys), flush=True)
    charge, total = prices_checked(a, raw, allkeys, known, t)
    save_inputs(a, raw, allkeys, charge, neighborhoods, roots, total, t)


def cli():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("repairs", type=Path)
    p.add_argument("cursors", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("name")
    return p


if __name__ == "__main__":
    p = cli()
    p.add_argument("--initialize", action="store_true")
    p.add_argument("--points", type=Path)
    p.add_argument("--pairs", action="store_true")
    p.add_argument("--minimum", type=int, default=0)
    p.add_argument("--mode", choices=["deep", "signed"], default="signed")
    run(p.parse_args())
