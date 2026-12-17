"""Screen pairs separately at each active signed challenge without enumerating duplicate signatures."""

import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from construct_records_bank import decode
from foundry_face import require
from stitches_dual_basis import anchors, cli
from stitches_dual_scan import pair, records


def run(a):
    t = time.process_time()
    f = a.folder
    raw = np.load(a.cursors / "dual/base.npz")["raw"]
    x = np.vstack([decode(p.read_bytes(), b"POINTS2") for p in a.points])[:, :667]
    keys, cost, _, v, _, _ = anchors(f)
    known = dict(zip(keys, cost.tolist(), strict=True))
    for tag in a.banks:
        if (f / (tag + ".prices")).exists():
            items = json.loads((f / (tag + ".prices")).read_bytes())
        else:
            items = zip(
                json.loads((f / (tag + ".keys")).read_bytes()),
                np.load(f / (tag + ".npz"))["B"].tolist(),
                strict=True,
            )
        for k, b in items:
            key = tuple(k)
            if b > known.get(key, 0):
                known[key] = b
    keys = list(known)
    B = np.array([known[k] for k in keys])
    M = incidence(keys, 667)
    gap = M @ x.T - B[:, None]
    roots = M @ v - B
    require(roots.min() >= 0, "tree feasibility")
    single = np.flatnonzero(gap.min(1) < 0)
    save(f / (a.name + ".single"), [[keys[j], int(B[j])] for j in single])
    covered = np.zeros(len(x), bool)
    rng = np.random.default_rng(8149)
    winners = []
    traces = []
    print(
        "primitives",
        len(B),
        "singletons",
        len(single),
        time.process_time() - t,
        flush=True,
    )
    for i in range(len(x)):
        if covered[i]:
            continue
        indices = []
        for slack in [0, 1]:
            avail = np.flatnonzero(gap[:, i] == slack)
            order = avail[np.lexsort((rng.random(len(avail)), -roots[avail]))]
            count = min(a.size // 2, len(order))
            ids = order[:count]
            extra = order[count:]
            if len(extra):
                ids = np.r_[
                    ids, rng.choice(extra, min(count, len(extra)), replace=False)
                ]
            indices.extend(ids.tolist())
            if slack == 0:
                left = len(indices)
        labels = [keys[j] for j in indices]
        q = gap[indices]
        edges, stats = pair(
            f / "pairs.so", raw, labels, q[:, i : i + 1], left, 1, a.size * 2 * a.size
        )
        if len(edges):
            cost = q[edges[:, 0]] + q[edges[:, 1]]
            hit = cost < edges[:, 2, None]
            gain = np.sum(hit[:, ~covered], axis=1)
            k = int(np.argmax(gain))
            covered |= hit[k]
            winners.extend(records(edges[[k]], labels, B[indices]))
        traces.append(
            {
                "point": i,
                "n": len(labels),
                "stats": stats.tolist(),
                "coverage": np.flatnonzero(covered).tolist(),
                "cpu": time.process_time() - t,
            }
        )
        print(traces[-1], flush=True)
        save(f / (a.name + ".json"), winners)
        save(f / (a.name + ".info"), traces)


if __name__ == "__main__":
    p = cli()
    p.add_argument("points", nargs="+", type=Path)
    p.add_argument("--banks", nargs="+", required=True)
    p.add_argument("--size", type=int, default=800)
    run(p.parse_args())
