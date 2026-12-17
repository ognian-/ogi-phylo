"""Index quartet contacts in the complete historical and edited projection bank."""

import argparse
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from foundry_face import require
from futures_dual_prices import Bank
from stitches_branch import panel
from turns_growth import screen
from turns_growth_picks import pick


def packed(bank, ids):
    sizes = bank.offsets[ids + 1] - bank.offsets[ids]
    out = np.zeros((len(ids), 65), np.int32)
    out[:, 0] = sizes
    for j in range(32):
        valid = np.flatnonzero(sizes > j)
        out[valid, j + 1] = bank.sites[bank.offsets[ids[valid]] + j]
    return out


def run(a):
    t = time.process_time()
    f = a.folder
    bank = Bank(f / "cache.npz")
    raw = np.load(a.cursors / "dual/base.npz")["raw"]
    X = panel(a.points)[:, :667]
    require(len(X) <= 64, "bitset width")
    masks = np.zeros(len(bank.B), np.uint64)
    for j, x in enumerate(X):
        masks[bank.slacks(x) == 0] |= np.uint64(1 << j)
    ids = np.flatnonzero(masks)
    ids = ids[np.argsort(bank.root[ids], kind="stable")]
    rows = packed(bank, ids)
    print("union", len(rows), time.process_time() - t, flush=True)
    count, corners = screen(raw, rows, a.turns / "growth/index.so")
    unique = np.unique(corners, axis=0)
    print(
        "corners", count, len(corners), len(unique), time.process_time() - t, flush=True
    )
    proposals = {}
    if len(unique):
        claims, _ = pick(
            raw, rows, unique, a.turns / "growth/respond.so", len(X), masks[ids]
        )
        for i, j in zip(*np.nonzero((claims >= 0).all(1)), strict=True):
            left, right = sorted(map(int, ids[claims[i, :, j]]))
            require(left != right, "distinct contexts")
            overlap = int(masks[left] & masks[right])
            if overlap not in proposals:
                proposals[overlap] = [left, right]
    coverage = 0
    chosen = []
    while True:
        best = max(
            proposals, key=lambda mask: (mask & ~coverage).bit_count(), default=0
        )
        if not (best & ~coverage):
            break
        coverage |= best
        i, j = proposals[best]
        chosen.append([[bank.key(i), bank.key(j)], [int(bank.B[i]), int(bank.B[j])], 1])
    save(f / (a.name + ".json"), chosen)
    summary = {
        "union": len(ids),
        "corners": len(unique),
        "responses": len(proposals),
        "selected": len(chosen),
        "covered": [j for j in range(len(X)) if coverage & (1 << j)],
        "cpu": time.process_time() - t,
    }
    save(f / (a.name + ".info"), summary)
    print(summary, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for k in ["folder", "cursors", "turns"]:
        p.add_argument(k, type=Path)
    p.add_argument("name")
    p.add_argument("points", nargs="+", type=Path)
    run(p.parse_args())
