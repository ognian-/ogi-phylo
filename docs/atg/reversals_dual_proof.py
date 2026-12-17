"""Issue short paths of exact tight-projection quartets."""

import json
import os
from itertools import combinations
from pathlib import Path

import numpy as np
import reach_records as rr
from futures_branch_roster import read_layer
from reversals_dual_premises import extract


def closure(labels, a, b, s, t):
    rows = np.flatnonzero(labels[:, a] == labels[:, b])
    prev = {s: None}
    queue = [s]
    for u in queue:
        good = rows[labels[rows, u] != labels[rows, a]]
        for r in good:
            for v in np.flatnonzero(labels[r] == labels[r, u]):
                if int(v) in prev:
                    continue
                queue.append(int(v))
                prev[int(v)] = (u, int(r))
                if v == t:
                    ans = []
                    while v != s:
                        w, r = prev[v]
                        ans.append((w, r, int(v)))
                        v = w
                    return ans[::-1]
    return []


def run(f, z):
    raw = np.array(rr.columns(*rr.data(f / "split/final/source.pb")), np.uint8)
    print("raw", raw.shape, flush=True)
    x = read_layer(f / "branch", "d3")[[52, 223, 229], :667]
    keys = extract(
        [f / "split/final", f / "branch/fiberproof", f / "branch/fiberproof2"]
    )
    keys.update({(int(j),): 0 for j in np.flatnonzero(raw.max(1))})
    for i in [0, 1, 2]:
        if not (z / f"pack{i}.npz").exists():
            continue
        d = np.load(z / f"pack{i}.npz")
        valid = [k for k, v in keys.items() if x[i, list(k)].sum() == v]
        labels = np.array(
            [
                np.unique(raw[list(k)].T, axis=0, return_inverse=True)[1].ravel()
                for k in valid
            ],
            np.int16,
        )
        for a in np.flatnonzero(d["score"][:, -1]):
            j = int(d["query"][a])
            cap = int(x[i, j] + raw[j].max() + 1)
            pairs = d["witness"][a, : cap * 2].reshape(-1, 2).tolist()
            print(i, j, cap, pairs, raw[j, pairs].tolist(), flush=True)
            missing = []
            steps = []
            for (a, b), (u, v) in combinations(pairs, 2):
                path = closure(labels, a, b, u, v)
                if not path:
                    a, b, u, v = u, v, a, b
                    path = closure(labels, a, b, u, v)
                if path:
                    steps.append([a, b, [[c, valid[k], e] for c, k, e in path]])
                else:
                    missing.append((a, b, u, v))
            print(
                i,
                "missing",
                missing,
                "sizes",
                [len(p) for _, _, p in steps if len(p) > 1],
                flush=True,
            )
            (z / f"proof{i}.json").write_text(
                json.dumps({"j": j, "pairs": pairs, "steps": steps})
            )


if __name__ == "__main__":
    run(Path(os.environ["F"]), Path(os.environ["Z"]))
