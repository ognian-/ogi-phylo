"""Combine frozen rounds, check challengers by exact substitution and export residual inputs."""

import argparse
import json
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from foundry_face import digest, require
from stitches_branch import output, panel


def offers(folder, names):
    rows = {}
    for name in names:
        for ext in (".json", ".single"):
            f = folder / (name + ext)
            if not f.exists():
                continue
            for row in json.loads(f.read_bytes()):
                if len(row) == 2:
                    key = (tuple(row[0]),)
                else:
                    key = tuple(sorted(map(tuple, row[0])))
                if key in rows:
                    old = rows[key]
                    require(
                        len(old) == len(row) and old[-1] == row[-1], "consistent claims"
                    )
                rows[key] = row
    return list(rows.values())


def matrix(rows):
    vectors = []
    rhs = []
    for row in rows:
        if len(row) == 2:
            u, r = row
            vectors.append(u)
            rhs.append(r)
        else:
            blocks, costs, bonus = row
            vectors.append([j for u in blocks for j in u])
            rhs.append(sum(costs) + bonus)
    return incidence(vectors, 667), np.array(rhs, np.int64)


def run(a):
    rows = offers(a.root, a.members)
    A, B = matrix(rows)
    X = panel(a.points)
    hit = A @ X[:, :667].T < B[:, None]
    left = ~hit.any(axis=0)
    save(a.root / (a.name + ".json"), [z for z in rows if len(z) == 3])
    save(a.root / (a.name + ".single"), [z for z in rows if len(z) == 2])
    if left.any():
        output(a.root / (a.name + ".points"), X[left])
    record = {
        "offers": len(rows),
        "unhit": np.flatnonzero(left).tolist(),
        "scores": hit.sum(axis=1).tolist(),
        "n": len(X),
        "covered": int((~left).sum()),
        "points": {p.name: digest(p) for p in a.points},
    }
    save(a.root / (a.name + ".info"), record)
    print(record, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("name")
    p.add_argument("points", nargs="+", type=Path)
    p.add_argument("--members", nargs="+", required=True)
    run(p.parse_args())
