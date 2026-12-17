"""Export candidate cycle rows to the common site bank, preserving both premises."""

import argparse
import json
from pathlib import Path

import numpy as np


def emit(root, tags, out, limit, overlap):
    d = np.load(root / "inputs.npz")
    q, b, ids, p = d["packed"], d["rhs"], d["id"], d["p"]
    hits = []
    for tag in tags:
        h = np.load(root / (tag + ".npz"))["hits"]
        h = h[(h[:, 5] == 0) | overlap]
        i, j = h[:, 0], h[:, 1]
        h = h[
            (q[i, 0] <= 32) & (q[j, 0] <= 32) & (ids[i] >= 117560) & (ids[j] >= 117560)
        ]
        hits.extend(sorted(h.tolist(), key=lambda z: (p[z[0]] + p[z[1]] - z[2], -z[3])))
    unique = {}
    for i, j, r, c, w, h, l in hits:
        a, b0 = (tuple(map(int, q[k, 1 : 1 + q[k, 0]])) for k in (i, j))
        key = tuple(sorted(a + b0))
        v = int(b[i] + b[j] + r)
        if key in unique and unique[key][0] >= v:
            continue
        unique[key] = (v, [int(ids[i]), int(ids[j]), r, int(b[i]), int(b[j]), a, b0])
        if len(unique) == limit:
            break
    print(len(hits), len(unique))
    (root / (out + ".json")).write_text(
        json.dumps([[k, v] for k, (v, w) in unique.items()])
    )
    (root / (out + "-proof.json")).write_text(
        json.dumps([w for v, w in unique.values()])
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("out")
    cli.add_argument("tags", nargs="+")
    cli.add_argument("--limit", type=int, default=20000)
    cli.add_argument("--overlap", action="store_true")
    emit(**vars(cli.parse_args()))
