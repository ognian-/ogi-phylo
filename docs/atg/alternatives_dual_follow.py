"""Reweight historical parents by common repair coordinates with paired perturbations."""

import argparse
import itertools
import time
from pathlib import Path

import numpy as np
from active_parity_project import query
from alternatives_dual import (
    POLICIES,
    SEED,
    layers,
    order,
    pays,
    price,
    representatives,
    save,
)
from alternatives_dual_data import HERE, load
from alternatives_dual_network import live
from construct_records_bank import decode
from foundry_face import require


def perturb(rows, d, rng, required):
    masks = rng.random((len(rows), 667))
    starts = []
    for i, r in enumerate(rows):
        drop = set(sorted(set(r) - required, key=lambda k: masks[i, k])[:d])
        core = tuple(k for k in r if k not in drop)
        require(
            len(core) == len(r) - d and len(core) >= 2 and required <= set(core),
            "unexpected drop",
        )
        starts.append(core)
    return starts


def one(folder, s, rows, reps, pts, prior, lp, helper, rng, force, avoid, d):
    total = 0
    start = perturb(rows, d, rng, force)
    screen = {}
    hits = {}
    for _ in range(d):
        keys = []
        ind = [0]
        jitter = []
        noise = rng.random((len(start), 667))
        for i, k in enumerate(start):
            for j in reps:
                if j in k or j in avoid:
                    continue
                keys.append(tuple(sorted((*k, j))))
                jitter.append(noise[i, j])
            ind.append(len(keys))
        total += len(keys)
        amount, flag, a, base = price(folder, s, keys)
        deficit = amount[:, None] - a @ pts[:, :667].T
        earlier = amount[:, None] - a @ prior[:, :667].T
        tight = amount - a @ lp[:667]
        score = (
            0.75 * deficit.max(axis=1)
            + 0.15 * tight
            + 0.10 * deficit.mean(axis=1)
            + 0.8 * flag
            + 1.25 * np.array(jitter)
            - 0.06 * np.clip(earlier, -2, 1).mean(axis=1)
        )
        start = [
            keys[i + int(np.argmax(score[i:j]))] for i, j in itertools.pairwise(ind)
        ]
        for j in np.flatnonzero(deficit.max(axis=1) + flag > 0):
            if flag[j]:
                screen[keys[j]] = int(base[j])
            if deficit[j].max() > 0:
                hits[keys[j]] = int(amount[j])
    choose = list(screen)[:384]
    if choose:
        raw = query(helper, s["raw"], choose, 5_000_000)
        for key, row in zip(choose, raw, strict=True):
            actual = int(row[2]) - screen[key]
            if actual > pts[:, list(key)].sum(axis=1).min():
                hits[key] = max(hits.get(key, 0), actual)
    return hits, total, len(choose)


def run(root, folder, n, seeds, label):
    t = time.process_time()
    p, _ = live(root, folder)
    s = np.load(folder / "state.npz")
    reps = representatives(s["raw"])
    target = decode(
        (root / HERE / "branch" / (label + ".point")).read_bytes(), b"POINTS2"
    )
    x = np.load(root / HERE / "growth/joint-round.npz")["x"]
    b = load(folder)
    a = b.rows
    a.sort_indices()
    g = b.rhs - a @ target[0]
    gap = b.rhs - a @ x
    ok = (
        (g == 0)
        & (gap > -1.5)
        & (np.diff(a.indptr) <= 32)
        & (np.diff(a.indptr) >= 14)
        & (np.minimum.reduceat(a.data, a.indptr[:-1]) == 1)
        & (np.maximum.reduceat(a.data, a.indptr[:-1]) == 1)
        & (np.maximum.reduceat(a.indices, a.indptr[:-1]) < 667)
    )
    h, w = layers(root)
    history = pays(root)
    inputs = (np.vstack([target[0], np.mean(p, axis=0), x])[:, :667], h, w, history)
    helper = root / "atg-active.yHXtlBEJ/parity/retest-follow/network"
    drift = np.sum(np.sign(target[0, :667] - p[:, :667]), axis=0)
    donors = [int(k) for k in np.argsort(drift, kind="stable") if drift[k] < 0]
    arrivals = [int(k) for k in np.argsort(-drift, kind="stable") if drift[k] > 0]
    trace = []
    union = {}
    for r in range(seeds):
        i = donors[r % len(donors)]
        j = arrivals[r % len(arrivals)]
        use = np.flatnonzero(
            ok & (a[:, i].toarray().ravel() == 1) & (a[:, j].toarray().ravel() == 0)
        )
        rng = np.random.default_rng(SEED + 512 + r)
        ids = rng.choice(use, min(6000, len(use)), replace=False)
        if len(ids) < n:
            continue
        keys = [tuple(map(int, a.indices[a.indptr[t] : a.indptr[t + 1]])) for t in ids]
        ranks, _ = order(keys, b.rhs[ids], inputs, n)
        depth = [3, 4, 5, 6][r % 4]
        for role in POLICIES:
            rng = np.random.default_rng(SEED + 1024 + r)
            rows = [keys[k] for k in ranks[role]]
            hits, total, queries = one(
                folder, s, rows, reps, target, p, x, helper, rng, {i}, {j}, depth
            )
            for key, v in hits.items():
                union[key] = max(union.get(key, 0), v)
            stat = {
                "at": r,
                "source": role,
                "force": i,
                "omit": j,
                "tested": total,
                "probes": queries,
                "hits": len(hits),
                "cpu": time.process_time() - t,
            }
            print(stat, flush=True)
            trace.append(stat)
            save(folder / (label + "-trace.json"), trace)
            if hits:
                save(folder / f"{label}-{r}-{role}.json", list(hits.items()))
                save(folder / f"{label}-hits.json", list(union.items()))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("label")
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--count", type=int, default=48)
    p.add_argument("--seeds", type=int, default=8)
    a = p.parse_args()
    run(a.root, a.folder, a.count, a.seeds, a.label)
