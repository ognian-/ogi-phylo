"""Filter completed triples by exact paid-site response equivalence, retaining pricing metadata."""

import argparse
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from construct_records_bank import decode
from foundry_face import require
from repairs_dual_hits import nominate, points
from repairs_dual_swaps import loadkeys


def unique_codes(Z):
    keys = (
        np.ascontiguousarray(Z)
        .view(np.dtype((np.void, Z.shape[1] * Z.dtype.itemsize)))
        .ravel()
    )
    return np.unique(keys, return_index=True, return_inverse=True)


def compress(codes, x0, pool, lp):
    code, first, classes = unique_codes(codes)
    base = codes[first]
    lookup = classes.ravel()
    out = {}
    print("primitive classes", len(code), flush=True)
    for begin in range(0, len(pool), 180000):
        src = pool[begin : begin + 180000].astype(np.int32)
        rows = lookup[src[:, :3]]
        fees = base[rows[:, 0]] + base[rows[:, 1]] + base[rows[:, 2]]
        fees[:, 0] -= src[:, 3]
        valid = np.flatnonzero((src[:, 3] > 0) & (fees[:, 0] < x0))
        margin = lp[src[valid, :3]].sum(axis=1) - src[valid, 3]
        order = valid[np.argsort(margin, kind="stable")]
        labels, indices, _ = unique_codes(fees[order])
        for z, idx in zip(labels, order[indices], strict=True):
            i, j, k, r = src[idx]
            price = lp[i] + lp[j] + lp[k] - r
            key = z.tobytes()
            if key not in out or price < out[key][0]:
                out[key] = (float(price), begin + int(idx))
    return np.array([v[1] for v in out.values()], int)


def run(a):
    t = time.process_time()
    root = a.parent / "branch"
    f = a.folder
    old = points(root)
    cases = [decode(p.read_bytes(), b"POINTS2") for p in a.points]
    pts = np.vstack([old, *cases])[:, :667]
    keys = loadkeys(f)
    costs = np.array(list(keys.values()), np.int64)
    labels = list(keys)
    M = incidence(labels, 667)
    # Site monotonicity gives an upper bound on the possible reduction from the first vector.
    x = pts[0]
    distance = int(np.maximum(0, x - pts).sum(axis=1).max())
    columns = np.flatnonzero(np.ptp(pts, axis=0))
    codes = np.column_stack([M @ x - costs, M[:, columns].toarray()]).astype(np.int16)
    lp = M @ np.load(root / "pass6.npz")["x"][:667] - costs
    z = np.load(f / "swaps.npy", mmap_mode="r")
    print(
        "loaded",
        time.process_time() - t,
        "moved",
        distance,
        "variable",
        len(columns),
        flush=True,
    )
    ids = compress(codes, 3 * distance, z, lp)
    print("unique", len(ids), time.process_time() - t, flush=True)
    np.save(f / (a.name + ".npy"), ids)
    chosen = []
    hits = np.zeros(len(pts), np.int64)
    for off in range(0, len(ids), 3000):
        use = z[ids[off : off + 3000]]
        candidates = [
            [[labels[i], labels[j], labels[k]], costs[[i, j, k]].tolist(), int(r)]
            for i, j, k, r in use
        ]
        reps, h = nominate(candidates, pts, np.load(root / "pass6.npz")["x"])
        hits += h
        chosen.extend(reps)
    chosen, _ = nominate(chosen, pts, np.load(root / "pass6.npz")["x"])
    print(
        "final",
        len(chosen),
        "old",
        int(sum(hits[: len(old)] > 0)),
        "new",
        int(sum(hits[len(old) :] > 0)),
        time.process_time() - t,
        flush=True,
    )
    tail = hits[len(old) :]
    for name, p in zip(a.points, cases, strict=True):
        print(name.name, int(sum(tail[: len(p)] > 0)), len(p))
        tail = tail[len(p) :]
    require(len(tail) == 0, "roster")
    save(f / (a.name + ".json"), chosen)
    save(f / (a.name + ".counts"), hits.tolist())


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("name")
    p.add_argument("points", nargs="*", type=Path)
    run(p.parse_args())
