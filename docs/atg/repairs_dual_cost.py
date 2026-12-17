"""Measure the marginal contribution to the merged bank by withdrawing only the new rows."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity import restore
from alternatives_dual import save
from construct_records_bank import decode
from foundry_face import require
from repairs_dual_hits import points
from turns_branch import load
from turns_dual_survivors import menu


def locate(folder):
    groups = {}
    start = None
    for name in ["core", "second", "edit", "revisit", "beam"]:
        z = json.loads((folder / (name + ".info")).read_text())
        if start is not None:
            require(start == z["parent"], "history chain")
        start = z["parent"]
        for label, count, kept in z["menus"]:
            if label in [
                "drop.json",
                "drop.pool",
                "changes.json",
                "double65.json",
                "beam-2.json",
            ]:
                groups[label] = np.arange(start, start + kept)
            start += kept
        require(z["rows"] == start, "range")
    require(len(groups) == 5, "groups")
    return groups


def run(a):
    t = time.process_time()
    root = a.folder.parent / "branch"
    groups = locate(root)
    b, d = load(root / "beam")
    ids = d["active"]
    paid = ids[d["y"] > 1e-8]
    z = points(a.parent / "branch")
    extras = ["initial.point", "alt.point"]
    pts = np.vstack([z, *[decode((root / p).read_bytes(), b"POINTS2") for p in extras]])

    # Verify mapped rows are actual generated claims, respecting duplicate removal.
    def key(M, r, i):
        row = M.getrow(i)
        return tuple(
            sorted(zip(row.indices.tolist(), row.data.tolist(), strict=True))
        ), int(r[i])

    assigned = np.concatenate(list(groups.values()))
    hit = np.zeros((len(assigned), len(pts)), bool)
    start = 0
    for name, rows in groups.items():
        A, B = menu(json.loads((a.folder / name).read_text()))
        A.sum_duplicates()
        known = {key(A, B, i) for i in range(len(B))}
        require(all(key(b.rows, b.rhs, i) in known for i in rows), "roster")
        for k in range(0, len(rows), 1600):
            ix = rows[k : k + 1600]
            hit[start : start + len(ix)] = b.rows[ix] @ pts.T < b.rhs[ix, None]
            start += len(ix)
    base = b.base + d["x"][: b.sites].sum()
    positive = {}
    for name, remove in [*groups.items(), ("all", assigned)]:
        cost = np.isin(paid, remove)
        loss = 0.0
        if cost.any():
            mask = np.ones(len(b.rhs), bool)
            mask[remove] = False
            rhs = b.rhs.copy()
            rhs[remove] = -(10**8)
            v, x, y, act = restore(b, b.rows, rhs, ids[mask[ids]])
            require(
                np.min(y) > -1e-6
                and np.max(rhs - b.rows @ x) < 2e-6
                and np.all(mask[act])
                and abs(v - (b.base + b.rhs[act] @ y)) < 1e-5,
                "withdrawal fit",
            )
            np.savez(a.folder / f"withdraw-{name}.npz", x=x, y=y, active=act)
            loss = float(base - v)
        chosen = np.isin(assigned, remove)
        hits = np.any(hit[chosen], axis=0)
        only = hits & ~np.any(hit[~chosen], axis=0)
        val = {
            "name": name,
            "rows": len(remove),
            "paid": int(sum(cost)),
            "loss": loss,
            "old": int(hits[: len(z)].sum()),
            "unique_among_own": int(only[: len(z)].sum()),
            "fresh": hits[len(z) :].tolist(),
            "cpu": time.process_time() - t,
        }
        print(val, flush=True)
        positive[name] = val
        save(a.folder / "withdraw.json", positive)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    run(p.parse_args())
