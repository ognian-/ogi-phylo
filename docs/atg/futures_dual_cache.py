"""Prepare the reusable projection bank, signed tree slacks and inverse site lists."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from foundry_face import digest, require
from stitches_dual_basis import anchors


def archive(a):
    t = time.process_time()
    root = a.old / "dual"
    folder = a.out
    keys, B, _, tree, _, _ = anchors(root)
    known = dict(zip(keys, B.tolist(), strict=True))
    for tag in ["first", "pair", "one", "remote", "nearest"]:
        if tag == "nearest":
            terms = json.loads((root / (tag + ".prices")).read_bytes())
        else:
            terms = zip(
                json.loads((root / (tag + ".keys")).read_bytes()),
                np.load(root / (tag + ".npz"))["B"].tolist(),
                strict=True,
            )
        for k, r in terms:
            name = tuple(k)
            if r > known.get(name, 0):
                known[name] = r
    first = len(known)
    print("edits", first, time.process_time() - t, flush=True)
    for k, r in json.loads((a.cursors / "growth/deeperbase.json").read_bytes()):
        name = tuple(k)
        if r > known.get(name, 0):
            known[name] = r
    print("united", len(known), time.process_time() - t, flush=True)
    supports = list(known)
    B = np.fromiter(known.values(), np.int64)
    M = incidence(supports, 667)
    require(
        max(np.diff(M.indptr)) <= 32
        and min(np.diff(M.indptr)) > 1
        and M.has_canonical_format
        and M.indices.max() < 667,
        "support",
    )
    reference = M @ tree - B
    require(reference.min() >= 0 and B.min() > 0, "tree feasibility")
    pricing = np.load(a.old / "branch/end.npz")["x"][:667]
    exposure = M @ pricing - B
    inv = M.tocsc()
    np.savez(
        folder / "cache.npz",
        B=B.astype(np.int16),
        tree=tree.astype(np.int16),
        base=reference.astype(np.int16),
        root=exposure,
        offsets=M.indptr,
        sites=M.indices.astype(np.uint16),
        starts=inv.indptr,
        rows=inv.indices,
        first=np.array(first),
    )
    report = {
        "count": len(known),
        "edges": M.nnz,
        "initial": first,
        "histogram": np.bincount(reference).tolist(),
        "cpu": time.process_time() - t,
        "sha": digest(folder / "cache.npz"),
    }
    save(folder / "cache.json", report)
    print(report, flush=True)


def cli():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("old", type=Path)
    p.add_argument("cursors", type=Path)
    p.add_argument("out", type=Path)
    return p


if __name__ == "__main__":
    archive(cli().parse_args())
