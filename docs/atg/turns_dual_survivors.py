"""Cross-check replacement counts and LP slack against the late d10 snapshot."""

import argparse
import functools
import json
import operator
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from construct_records_bank import decode
from foundry_face import digest, require


def menu(items):
    rows = []
    for r in items:
        if len(r) == 3:
            sets, costs, bonus = r
            cols = functools.reduce(operator.iadd, sets, [])
            charge = sum(costs) + bonus
        else:
            _i, _j, bonus, p, q, u, v = r
            cols = u + v
            charge = bonus + p + q
        require(
            0 <= min(cols) <= max(cols) < 667
            and len(cols) <= 96
            and 0 < charge < 10000,
            "offer dimensions",
        )
        rows.append((cols, charge))
    A = incidence([u for u, v in rows], 667)
    A.sum_duplicates()
    return A, np.array([v for u, v in rows])


def run(root, folder):
    b = root / "branch"
    x = np.load(b / "pass3.npz")["x"][:667]
    panels = {
        p: decode((b / (p + ".points")).read_bytes(), b"POINTS2")[:, :667]
        for p in ["known", "broad", "late"]
    }
    require(
        all((points.sum(axis=1) == 252).all() for points in panels.values()),
        "assignment target",
    )
    roster = {}
    for name in [
        "tight.pool",
        "union.extra",
        "second.extra",
        "third.extra",
        "full.pool",
        "late.pool",
        "late.extra",
        "initial.json",
    ]:
        path = (
            (root / "growth" / name)
            if name != "initial.json"
            else root / "triples/initial.json"
        )
        A, rhs = menu(json.loads(path.read_bytes()))
        cuts = rhs - A @ x
        hits = {p: (rhs[:, None] - A @ pts.T) > 0 for p, pts in panels.items()}
        valid = cuts > 1e-6
        counts = {p: int(np.sum(h.any(axis=0))) for p, h in hits.items()}
        priced = {p: int(np.sum(h[valid].any(axis=0))) for p, h in hits.items()}
        print(name, len(cuts), int(valid.sum()), counts, priced, flush=True)
        roster[name] = {
            "sha": digest(path),
            "count": len(cuts),
            "violated": int(valid.sum()),
            "hits": counts,
            "lp_hits": priced,
        }
    save(folder / "cross.json", roster)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    a = p.parse_args()
    run(a.folder.parent, a.folder)
