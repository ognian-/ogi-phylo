"""Audit transfer distances, stage membership and distances to old families."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from construct_records_bank import decode
from turns_branch import load


def distances(x, y):
    require(
        x.ndim == 2 and y.ndim == 2 and min(x.shape[1], y.shape[1]) >= 667, "columns"
    )
    u = x[:, :667]
    v = y[:, :667]
    require(
        min(u.min(), v.min()) >= 0
        and np.all(u.sum(axis=1) == 252)
        and np.all(v.sum(axis=1) == 252),
        "budget 627",
    )
    return np.maximum(u[:, None, :] - v[None, :, :], 0).sum(axis=2)


def audit(root, name, roster):
    b, d = load(root / name)
    cuts = [
        json.loads((root / (s + ".info")).read_bytes())["rows"]
        for s in ("base", "union", "triad", "pass2", "pass3", "pass4", "pass5", name)
    ]
    out = {}
    earlier = []
    for path in roster:
        p = decode(path.read_bytes(), b"POINTS2")
        miss = []
        for i in range(0, len(p), 6):
            failed = b.evaluate(p[i : i + 6]) < 0
            miss.extend(np.stack([failed[:j].sum(axis=0) for j in cuts]).T.tolist())
        distances(p, p)
        nearest = [distances(p, q).min(axis=1).tolist() for q in earlier]
        living = (np.array(miss) == 0).sum(axis=0).tolist()
        print(path.name, living, [min(q) for q in nearest], flush=True)
        out[path.name] = {
            "sha": sha(path.read_bytes()),
            "earlier_nearest": nearest,
            "eliminating_rows": miss,
            "live": living,
        }
        earlier.append(p)
    distinct = len(np.unique(np.vstack(earlier)[:, :667], axis=0))
    (root / (name + ".audit")).write_bytes(
        encode(
            {
                "checkpoints": cuts,
                "panels": out,
                "site_distinct": distinct,
                "objective": 375 + d["x"][:667].sum(),
            }
        )
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("name")
    cli.add_argument("roster", type=Path, nargs="+")
    audit(**vars(cli.parse_args()))
