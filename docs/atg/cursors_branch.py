"""Price second projections against surviving d10 cost assignments."""

import argparse
from pathlib import Path

import bundles_integer as bi
import construct_records_bank as banks
import numpy as np
from construct_records import require


def prepare(root, prefix, point_path):
    b, s, _recipes, d = bi.problem(root, prefix)
    pts = banks.decode(point_path.read_bytes(), b"POINTS2")
    for start in range(0, len(pts), 8):
        require((b.verify(pts[start : start + 8]) == 625).all(), "input panel")
    coeff = b.rows
    lengths = np.diff(coeff.indptr)
    clean = coeff.copy()
    clean.data = (clean.data != 1).astype(np.int32)
    ok = (np.asarray(clean.sum(axis=1)).ravel() == 0) & (
        coeff[:, 667:].getnnz(axis=1) == 0
    )
    eligible = np.flatnonzero(ok & (lengths >= 2) & (lengths <= 64))
    print("eligible", len(eligible), len(b.rhs))
    vectors = np.vstack([pts[:, :667], d["x"][:667]])
    paid = np.zeros(len(b.rhs))
    paid[d["active"]] = d["y"]
    # Add singleton projections at their universal state-count floor.
    M = coeff[eligible, :667]
    pr = np.zeros((len(eligible) + 667, 65), dtype=np.int32)
    for i in range(len(eligible)):
        v = M.indices[M.indptr[i] : M.indptr[i + 1]]
        pr[i, 0] = len(v)
        pr[i, 1 : len(v) + 1] = v
    pr[-667:, 0] = 1
    pr[-667:, 1] = np.arange(667)
    rhs = np.r_[b.rhs[eligible], np.zeros(667, dtype=np.int64)]
    gap = np.vstack((M @ vectors.T, vectors.T)) - rhs[:, None]
    require(gap.min() > -1e-6 and np.max(gap) < 32767, "proposal prices")
    slack = gap[:, :-1].round().astype(np.int16)
    print(
        "pricing",
        np.bincount(slack.min(axis=1))[:12],
        sum(gap[:, -1] < 1e-6),
        sum(gap[:, -1] < 1),
    )
    print("binding frequency", np.bincount((slack == 0).sum(axis=1)), flush=True)
    np.savez(
        root / "inputs.npz",
        raw=s.raw,
        packed=pr,
        rhs=rhs,
        g=slack,
        p=gap[:, -1],
        paid=np.r_[paid[eligible], np.zeros(667)],
        id=np.r_[eligible, -1 - np.arange(667)],
        X=vectors,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("point_path", type=Path)
    prepare(**vars(cli.parse_args()))
