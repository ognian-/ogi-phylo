"""Price synchronized edits within each ancestral triple context."""

import itertools
import json
import time

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from repairs_triple_scan import projector
from stitches_dual_basis import cli


def shortlist(z, keys, root, history, count):
    M = incidence(keys, 667)
    lp = M @ root - z["B"]
    q = z["q"]
    gap = M @ history.T - z["B"][:, None]
    activity = np.exp(np.clip(-gap, -8, 2)).mean(1)
    score = q.min(1) + 0.1 * q.mean(1) + 0.02 * lp - 0.03 * activity
    adj = z["adj"]
    ind = z["indptr"]
    ids = []
    for i, j in itertools.pairwise(ind):
        group = adj[i:j]
        keep = group[np.argsort(score[group], kind="stable")[:count]]
        ids.append(keep)
    return ids, lp


def run(a):
    t = time.process_time()
    z = np.load(a.folder / (a.bank + ".npz"))
    keys = json.loads((a.folder / (a.bank + ".keys")).read_bytes())
    history = np.vstack(
        [
            np.load(a.repairs / ("branch/" + name + ".npz"))["x"]
            for name in ["initial", "alt", "third"]
        ]
    )
    x = np.load(a.repairs / "branch/cross.npz")["x"][:667]
    width = a.width
    ids, lp = shortlist(z, keys, x, history, width)
    B = z["B"]
    q = z["q"]
    rank = projector(a.repairs / "triples/rank.so", z["labels"])
    lookup = np.arange(width)
    matrix = (
        np.array(np.meshgrid(lookup, lookup, lookup, indexing="ij")).reshape(3, -1).T
    )
    groups = np.full((len(ids), width), -1, np.int32)
    for i, items in enumerate(ids):
        groups[i, : len(items)] = items
    roots = z["roots"]
    count = 0
    raw_count = 0
    hits = []
    ledger = {}
    shortlist_rows = []
    for start in range(0, len(roots), max(1, 150000 // len(matrix))):
        chunk = roots[start : start + max(1, 150000 // len(matrix))]
        triples = np.column_stack(
            [
                groups[c[:, None], d[None, :]].ravel()
                for c, d in zip(chunk.T, matrix.T, strict=True)
            ]
        )
        triples = np.sort(triples, axis=1)
        valid = triples[
            (triples[:, 0] >= 0)
            & (triples[:, 0] < triples[:, 1])
            & (triples[:, 1] < triples[:, 2])
        ]
        raw_count += len(valid)
        keep = np.unique(valid, axis=0)
        if not len(keep):
            continue
        r = rank(keep)
        count += len(keep)
        cost = sum(q[i] for i in keep.T) - r[:, None]
        gap = r - lp[keep].sum(1)
        wins = (cost.min(1) < 0) & (r > 0)
        candidate = np.flatnonzero((r > 0) & ((cost.min(1) <= 0) | (gap > -0.1)))
        if len(candidate):
            shortlist_rows.append(np.column_stack([keep[candidate], r[candidate]]))
        for idx in np.unique(
            np.packbits(cost[wins] < 0, axis=1), axis=0, return_index=True
        )[1]:
            j = np.flatnonzero(wins)[idx]
            mask = tuple(cost[j] < 0)
            if mask not in ledger:
                ledger[mask] = [
                    [keys[i] for i in keep[j]],
                    B[keep[j]].tolist(),
                    int(r[j]),
                ]
        if ledger:
            save(a.folder / (a.name + ".json"), list(ledger.values()))
        hits.extend(
            np.column_stack([keep[wins], r[wins]]).tolist()[: max(0, 5000 - len(hits))]
        )
        if count % 750000 < 150000:
            print(
                "step",
                count,
                "tight",
                sum(map(len, shortlist_rows)),
                time.process_time() - t,
                flush=True,
            )
    save(a.folder / (a.name + ".json"), list(ledger.values()))
    compact = {}
    for i, j, k, r in hits:
        key = tuple(q[i] + q[j] + q[k] - r)
        compact.setdefault(
            key, [[keys[i], keys[j], keys[k]], B[[i, j, k]].tolist(), int(r)]
        )
    save(a.folder / (a.name + "-prefix.json"), list(compact.values()))
    panel = (
        np.unique(np.vstack(shortlist_rows), axis=0)
        if shortlist_rows
        else np.empty((0, 4))
    )
    deficits = np.zeros(len(panel), np.int16)
    for i in range(0, len(panel), 50000):
        ii, jj, kk, rr = panel[i : i + 50000].T
        deficits[i : i + 50000] = rr - (q[ii] + q[jj] + q[kk]).min(axis=1)
    np.save(a.folder / (a.name + ".npy"), panel)
    out = {
        "roots": len(roots),
        "width": width,
        "queries": raw_count,
        "ranked": count,
        "hits": int(np.sum(deficits > 0)),
        "retained": len(panel),
        "cpu": time.process_time() - t,
    }
    save(a.folder / (a.name + ".info"), out)
    print(out, flush=True)


if __name__ == "__main__":
    p = cli()
    p.add_argument("--width", type=int, default=8)
    p.add_argument("--bank", default="first")
    run(p.parse_args())
