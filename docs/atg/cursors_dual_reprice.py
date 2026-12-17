"""Re-separate intersections from paid and near-tight projection rows after each hard refit."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity import restore
from alternatives_dual import save
from bundles_integer import assess
from construct_records_bank import Bank
from cursors_branch_price import price
from cursors_dual_search import expand
from foundry_face import require
from preserve_branch import pay
from scipy import sparse


def clean_rows(b, n):
    M = b.rows[:n]
    vals = np.diff(M.indptr)
    clean = M.copy()
    clean.data = (clean.data != 1).astype(np.int32)
    ok = (np.asarray(clean.sum(axis=1)).ravel() == 0) & (M[:, 667:].getnnz(axis=1) == 0)
    return np.flatnonzero(ok & (vals >= 2) & (vals <= 32) & (b.rhs[:n] > 0))


def pack(A, ids):
    M = A[ids]
    width = np.diff(M.indptr)
    out = np.zeros((len(ids), 65), np.int32)
    out[:, 0] = width
    i, j = M.nonzero()
    out[i, 1 + np.arange(len(j)) - M.indptr[i]] = j
    return out


def select(ids, gap, y, seed, noise, mode):
    first = ids[np.flatnonzero(y[ids] > 1e-8)]
    if mode == "paid":
        mask = (y[ids] <= 1e-8) & (gap[ids] < 1 - 1e-6)
        tight = ids[mask & (gap[ids] < 0.015)]
    else:
        mask = (y[ids] <= 1e-8) & (gap[ids] < 0.75)
        tight = ids[mask & (gap[ids] < 1e-7)]
    rest = ids[mask & (gap[ids] >= (0.015 if mode == "paid" else 1e-7))]
    add = np.random.default_rng(seed).choice(
        rest, size=min(len(rest), noise), replace=False
    )
    allrows = np.r_[first, tight, add]
    if mode == "all":
        return np.random.default_rng(seed + 100).permutation(allrows), len(allrows)
    return allrows, len(first)


def run(a):
    t = time.process_time()
    f = a.folder
    raw = np.load(f / "base.npz")["raw"]
    start = f / a.start
    d = np.load(start.with_suffix(".npz"))
    matrix = sparse.load_npz(start.with_suffix(".csr.npz"))
    b = Bank(667, 375, matrix, d["B"], {})
    del matrix
    n = json.loads(start.with_suffix(".info").read_text())["prior"]
    ids = clean_rows(b, n)
    x, active, y = d["x"], d["active"], d["y"]
    new = []
    records = []
    history = set()
    for step in range(a.rounds):
        v = b.base + x[:667].sum()
        slack = b.rows @ x - b.rhs
        weights = np.zeros(len(b.rhs))
        weights[active] = y
        mode = "paid" if step % 2 == 0 else "all"
        if a.mode:
            mode = a.mode
        candidates, pivots = select(
            ids,
            slack,
            weights,
            a.seed + step,
            a.noise if mode == "paid" else a.random,
            mode,
        )
        print(
            "input",
            step,
            v,
            mode,
            len(candidates),
            pivots,
            time.process_time() - t,
            flush=True,
        )
        q = pack(b.rows, candidates)
        g = np.full((len(q), 61), 1000, dtype=np.int16)
        hits, stats = price(a.lib, raw, q, g, slack[candidates], pivots, True, a.cap)
        require(len(hits) < a.cap, "pool cap")
        print("hits", len(hits), stats.tolist(), time.process_time() - t, flush=True)
        if not len(hits):
            records.append(
                {
                    "step": step,
                    "v": float(v),
                    "stats": stats.tolist(),
                    "cpu": time.process_time() - t,
                }
            )
            continue
        left, right = candidates[hits[:, 0]], candidates[hits[:, 1]]
        bonus = hits[:, 2]
        order = np.argsort(slack[left] + slack[right] - bonus, kind="stable")
        novel = []
        for i in order:
            l, r = sorted([int(left[i]), int(right[i])])
            if (l, r) in history:
                continue
            u = b.rows.indices[b.rows.indptr[l] : b.rows.indptr[l + 1]].tolist()
            w = b.rows.indices[b.rows.indptr[r] : b.rows.indptr[r + 1]].tolist()
            row = [l, r, int(bonus[i]), int(b.rhs[l]), int(b.rhs[r]), u, w]
            novel.append((sorted(u + w), sum(row[2:5])))
            new.append(row)
            history.add((l, r))
            if len(novel) >= a.keep:
                break
        size = len(b.rhs)
        b = expand(b, novel)
        retained = active[y > 1e-9]
        v, x, y, active = restore(
            b, b.rows, b.rhs, np.r_[retained, np.arange(size, len(b.rhs))]
        )
        fit = pay(active, y)
        exact = assess(b, int(v - 1e-5), fit)
        info = {
            "step": step,
            "mode": mode,
            "candidates": len(candidates),
            "pivots": pivots,
            "stats": stats.tolist(),
            "added": len(novel),
            "rows": len(b.rhs),
            "v": float(v),
            "paid": len(fit),
            "newpaid": sum(i >= size for i, m in fit),
            "exact": exact,
            "cpu": time.process_time() - t,
            "prior": n,
        }
        print(info, flush=True)
        records.append(info)
        name = f / (a.name + str(step))
        np.savez(name.with_suffix(".npz"), x=x, y=y, active=active, B=b.rhs)
        save(name.with_suffix(".info"), info)
        save(name.with_suffix(".extra"), new)
        if a.save or v > 626.0001:
            sparse.save_npz(name.with_suffix(".csr.npz"), b.rows, compressed=False)
        if v > 626.0001 and not a.continue_after:
            break
    save(f / (a.name + "-log.json"), records)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("lib", type=Path)
    p.add_argument("name")
    p.add_argument("--start", default="joined")
    p.add_argument("--seed", type=int, default=32768)
    p.add_argument("--noise", type=int, default=104000)
    p.add_argument("--random", type=int, default=5400)
    p.add_argument("--rounds", type=int, default=10)
    p.add_argument("--cap", type=int, default=1000000)
    p.add_argument("--mode", choices=["all", "paid"])
    p.add_argument("--keep", type=int, default=2500)
    p.add_argument("--continue-after", action="store_true")
    p.add_argument("--save", action="store_true")
    run(p.parse_args())
