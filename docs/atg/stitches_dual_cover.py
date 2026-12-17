"""Steer on a refreshed panel, retaining all exact pair responses by compressed primitive class."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from construct_records_bank import decode
from foundry_face import require
from stitches_dual_scan import records


def choose(Q, edges, lp):
    require(Q.min() > -1000 and Q.max() < 1000, "gap range")
    q = Q.astype(np.int16)
    _, classes = np.unique(q, axis=0, return_inverse=True)
    classes = classes.ravel()
    left, right, bonus = edges[:, :3].T
    n = int(classes.max() + 1)
    code = (classes[left] * n + classes[right]) * 512 + bonus
    margin = lp[left] + lp[right] - bonus
    order = np.argsort(margin, kind="stable")
    _, first = np.unique(code[order], return_index=True)
    ids = order[first]
    baseline = np.zeros(q.shape[1], bool)
    chosen = []
    used = set()
    for _ in range(len(baseline)):
        best = 0
        pick = None
        for start in range(0, len(ids), 3000):
            j = ids[start : start + 3000]
            r = q[left[j]] + q[right[j]] < bonus[j, None]
            r[:, baseline] = False
            gain = r.sum(1)
            i = int(np.argmax(gain - margin[j] * 0.0001))
            new = gain[i]
            if new > best or (new > 0 and new == best and margin[j[i]] < margin[pick]):
                best = new
                pick = int(j[i])
        if best == 0:
            break
        require(pick not in used, "repeat")
        used.add(pick)
        baseline |= q[left[pick]] + q[right[pick]] < bonus[pick]
        chosen.append(pick)
    return edges[chosen], baseline, len(ids)


def run(a):
    t = time.process_time()
    keys = json.loads((a.folder / (a.tag + ".support")).read_bytes())
    z = np.load(a.folder / (a.tag + ".edges.npz"))
    M = incidence(keys, 667)
    points = [decode(p.read_bytes(), b"POINTS2")[:, :667] for p in a.points]
    x = np.vstack(points)
    lp = M @ np.load(a.root / "branch/cross.npz")["x"][:667] - z["B"]
    gap = M @ x.T - z["B"][:, None]
    winners, hits, n = choose(gap, z["edges"], lp)
    rows = records(winners, keys, z["B"])
    save(a.folder / (a.name + ".json"), rows)
    stats = {
        "offer_count": len(z["edges"]),
        "classes": n,
        "selected": len(rows),
        "coverage": int(hits.sum()),
        "panel": len(hits),
        "cpu": time.process_time() - t,
    }
    stats["hits"] = {}
    for path, sample in zip(a.points, points, strict=True):
        stats["hits"][path.name] = int(hits[: len(sample)].sum())
        hits = hits[len(sample) :]
    save(a.folder / (a.name + ".info"), stats)
    print(stats, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("tag")
    p.add_argument("name")
    p.add_argument("points", nargs="+", type=Path)
    run(p.parse_args())
