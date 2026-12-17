"""Screen bounded, coherent Hamming trees at equality on d10."""

import argparse
import ctypes
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from construct_records_bank import decode
from cursors_dual_reprice import clean_rows, pack
from turns_branch import load


def validate(raw, points):
    require(raw.shape == (667, 298) and raw.max() <= 3, "d10 projection dimensions")
    require(
        np.array_equal(raw.max(axis=1), [len(set(k)) - 1 for k in raw]),
        "noncanonical labels",
    )
    require(
        0 < len(points) <= 256 and points.ndim == 2 and points.shape[1] >= 667,
        "panel dimensions",
    )
    require(
        np.all(points[:, :667] >= 0) and np.all(points[:, :667].sum(axis=1) == 253),
        "d10 site excesses",
    )


def run(a):
    t = monotonic()
    b, _d = load(a.prefix)
    raw = np.ascontiguousarray(np.load(a.raw)["raw"], dtype=np.uint8)
    pts = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.points])
    validate(raw, pts)
    require((b.objective(pts) == 628).all(), "objective")
    ids = clean_rows(b, 876707)
    subset = b.rows[ids, :667]
    x = pts[:, :667]
    single = raw.max(axis=1).astype(int)
    cost = x + single
    eligible = np.zeros(len(ids), bool)
    caps = subset @ single + b.rhs[ids]
    for u in range(0, len(cost), 16):
        eligible |= (subset @ cost[u : u + 16].T == caps[:, None]).any(axis=1)
    ids = ids[eligible]
    rhs = np.ascontiguousarray(caps[eligible], dtype=np.int32)
    M = pack(b.rows, ids)
    print("project", len(ids), len(cost), round(monotonic() - t, 2), flush=True)
    fn = ctypes.CDLL(str(a.lib)).check_all
    I, P = ctypes.c_int, ctypes.c_void_p
    fn.argtypes = [P, P, P, I, P, I, P, P, I]
    fn.restype = I
    out = np.zeros((len(ids), 6), dtype=np.int32)
    cost = np.ascontiguousarray(cost, dtype=np.int32)
    failure = np.zeros((len(ids), len(cost)), np.uint32)
    for z in range(0, len(ids), 30000):
        n = min(30000, len(ids) - z)
        require(
            fn(
                raw.ctypes.data,
                M[z:].ctypes.data,
                rhs[z:].ctypes.data,
                n,
                cost.ctypes.data,
                len(cost),
                out[z:].ctypes.data,
                failure[z:].ctypes.data,
                a.mode,
            ),
            "C++ scan",
        )
        print("chunk", z, np.sum(out[:, 3] > 0), round(monotonic() - t, 2), flush=True)
    np.savez(
        a.out.with_suffix(".npz"),
        ids=ids,
        M=M,
        rhs=rhs,
        out=out,
        cost=cost,
        failure=failure,
    )
    print(
        "counts",
        np.unique(out[:, 1], return_counts=True),
        np.unique(out[:, 2], return_counts=True),
        flush=True,
    )
    take = out[:, 1] == a.mode
    print(
        "totals",
        int(take.sum()),
        "missing",
        (take & (out[:, 3] == 0)).sum(),
        "tests",
        out[:, 4].sum(),
        "distinct",
        out[:, 5].sum(),
        "invalid",
        int((failure != 0).sum()),
        "victims",
        int(failure.any(axis=0).sum()),
        "rows",
        int(failure.any(axis=1).sum()),
        flush=True,
    )
    for j in np.flatnonzero(failure.any(axis=1))[:4]:
        print(
            "row",
            ids[j],
            M[j, 1 : M[j, 0] + 1].tolist(),
            out[j].tolist(),
            np.unique(failure[j]).tolist(),
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["prefix", "raw", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("points", type=Path, nargs="+")
    cli.add_argument("--mode", type=int, default=0)
    run(cli.parse_args())
