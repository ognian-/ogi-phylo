"""Explore forced complements after observing the common two-unit replacement."""

import argparse
import itertools
import time
from pathlib import Path

import numpy as np
from active_parity_project import query
from alternatives_dual import (
    SEED,
    layers,
    order,
    pays,
    price,
    representatives,
    save,
)
from alternatives_dual_data import load
from alternatives_dual_network import live


def run(root, folder, n):
    t = time.process_time()
    p, x = live(root, folder)
    s = np.load(folder / "state.npz")
    reps = representatives(s["raw"])
    b = load(folder)
    a = b.rows
    a.sort_indices()
    g = b.rhs[:, None] - a @ p.T
    gap = b.rhs - a @ x
    tight = (
        (a[:, 371].toarray().ravel() == 1)
        & (a[:, 494].toarray().ravel() == 0)
        & (np.diff(a.indptr) <= 32)
        & (np.diff(a.indptr) >= 16)
        & (np.minimum.reduceat(a.data, a.indptr[:-1]) == 1)
        & (np.maximum.reduceat(a.data, a.indptr[:-1]) == 1)
        & (np.maximum.reduceat(a.indices, a.indptr[:-1]) < 667)
    )
    use = np.flatnonzero(tight & (g.max(axis=1) == 0) & (gap > -1.2))
    rng = np.random.default_rng(SEED + 41)
    ids = rng.choice(use, min(7500, len(use)), replace=False)
    keys = [tuple(map(int, a.indices[a.indptr[j] : a.indptr[j + 1]])) for j in ids]
    known = {
        a.indices[a.indptr[j] : a.indptr[j + 1]].astype(np.int32).tobytes()
        for j in np.flatnonzero(tight)
    }
    h, w = layers(root)
    challenge = np.vstack([p, x])[:, :667]
    inputs = (np.vstack([np.mean(p[:4], axis=0), p[4], x])[:, :667], h, w, pays(root))
    ranks, _ = order(keys, b.rhs[ids], inputs, n)
    del b, a
    helper = root / "atg-active.yHXtlBEJ/parity/retest-follow/network"
    out = {}
    print("start", len(ids), len(known), time.process_time() - t, flush=True)
    for r, focus in enumerate([0, 2, 4, 1, 3]):
        for role in ["spectral", "direct", "minimax", "shuffle"]:
            selected = [keys[i] for i in ranks[role]]
            starts = []
            d = [2, 4, 3, 6, 5][r]
            for row in selected:
                free = [j for j in row if j != 371]
                starts.append(
                    tuple(
                        sorted(
                            [
                                371,
                                *rng.choice(
                                    free, len(free) - d, replace=False
                                ).tolist(),
                            ]
                        )
                    )
                )
            found = {}
            screen = {}
            tested = 0
            for stage in range(d):
                trials = []
                ptr = [0]
                for row in starts:
                    trials.extend(
                        tuple(sorted((*row, j)))
                        for j in reps
                        if j != 494 and j not in row
                    )
                    ptr.append(len(trials))
                rhs, flag, m, base = price(folder, s, trials)
                tested += len(trials)
                gap = rhs[:, None] - m @ challenge.T
                score = (
                    0.6 * gap[:, focus]
                    + 0.3 * gap[:, :5].max(axis=1)
                    + 0.1 * gap[:, 5]
                    + flag * 0.9
                    + rng.random(len(trials)) * 1.6
                )
                starts = [
                    trials[i + int(np.argmax(score[i:j]))]
                    for i, j in itertools.pairwise(ptr)
                ]
                for k in np.flatnonzero(gap[:, :5].max(axis=1) + flag > 0):
                    key = trials[k]
                    if np.asarray(key, np.int32).tobytes() in known:
                        continue
                    if gap[k, :5].max() > 0:
                        found[key] = int(rhs[k])
                    if flag[k]:
                        screen[key] = (
                            float(gap[k, :5].mean() + 0.1 * gap[k, 5]),
                            int(base[k]),
                        )
            probe = sorted(screen, key=lambda k: -screen[k][0])[:320]
            if probe:
                actual = query(helper, s["raw"], probe, 5_000_000)
                for key, rec in zip(probe, actual, strict=True):
                    value = int(rec[2]) - screen[key][1]
                    if value > p[:, list(key)].sum(axis=1).min():
                        found[key] = max(found.get(key, 0), value)
            for key, v in found.items():
                out[key] = max(out.get(key, 0), v)
            print(
                r,
                role,
                tested,
                len(screen),
                len(probe),
                len(found),
                len(out),
                round(time.process_time() - t, 3),
                flush=True,
            )
            if found:
                save(folder / f"shift-{r}-{role}.json", list(found.items()))
                save(folder / "shift.json", list(out.items()))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--count", type=int, default=48)
    a = p.parse_args()
    run(a.root, a.folder, a.count)
