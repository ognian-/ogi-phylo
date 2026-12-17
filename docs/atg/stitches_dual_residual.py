"""Compress exact challenger margins and recover every reachable held-out repair."""

import json
import time

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from foundry_face import require
from repairs_dual_collect import compress
from stitches_dual_basis import cli
from stitches_dual_grade import panels
from turns_dual_survivors import menu


def challenge(a):
    data = panels(a.repairs, a.folder)
    pts = np.vstack([data[t] for t in ("train", "near", "other", "distant")])
    return pts


def positive(A, B, pts):
    hits = A @ pts.T < B[:, None]
    return np.any(hits, axis=0)


def run(a):
    t = time.process_time()
    f = a.folder
    pts = challenge(a)
    x = pts[0]
    distance = int(np.maximum(0, x - pts).sum(axis=1).max())
    columns = np.flatnonzero(np.ptp(pts, axis=0))
    labels = json.loads((f / "first.keys").read_bytes())
    M = incidence(labels, 667)
    LP = np.load(a.repairs / "branch/cross.npz")["x"][:667]
    costs = np.load(f / "first.npz")["B"]
    codes = np.column_stack([M @ x - costs, M[:, columns].toarray()]).astype(np.int16)
    z = np.load(f / "frozen.npy", mmap_mode="r")
    ids = compress(codes, 3 * distance, z, M @ LP - costs)
    print(
        "ids",
        len(ids),
        "axes",
        len(columns),
        "radius",
        distance,
        time.process_time() - t,
        flush=True,
    )
    rep = {}
    for lo in range(0, len(ids), 3000):
        group = z[ids[lo : lo + 3000]]
        candidates = [
            [[labels[i], labels[j], labels[k]], costs[[i, j, k]].tolist(), int(r)]
            for i, j, k, r in group
        ]
        A, B = menu(candidates)
        hits = np.packbits(A @ pts.T < B[:, None], axis=1)
        gap = B - A @ LP
        for i, k in enumerate(hits):
            if k.any():
                key = k.tobytes()
                if key not in rep or gap[i] > rep[key][0]:
                    rep[key] = (gap[i], candidates[i])
    rows = [v[1] for v in rep.values()]
    A, B = menu(rows)
    full = positive(A, B, pts)
    old = positive(*menu(json.loads((f / "locked.json").read_bytes())), pts)
    require((old <= full).all(), "positive subset")
    remaining = ~old
    chosen = []
    hits = A @ pts.T < B[:, None]
    while np.any(hits[:, remaining]):
        j = int(np.argmax(np.sum(hits[:, remaining], axis=1)))
        chosen.append(rows[j])
        remaining[hits[j]] = False
    report = {
        "radius": distance,
        "columns": len(columns),
        "compressed": len(ids),
        "classes": len(rows),
        "scores": [
            int(full[:12].sum()),
            int(full[12:60].sum()),
            int(full[60:-1].sum()),
            int(full[-1]),
        ],
        "extra": len(chosen),
        "cpu": time.process_time() - t,
    }
    save(f / (a.name + ".json"), chosen)
    save(f / (a.name + ".info"), report)
    save(f / (a.name + ".pool"), rows)
    print(report, flush=True)


if __name__ == "__main__":
    run(cli().parse_args())
