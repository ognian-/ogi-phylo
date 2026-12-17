"""Enumerate all single transfers after projecting out occurrences."""

import argparse
import ctypes
from pathlib import Path

import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require
from construct_records_bank import decode
from repairs_branch import roster, write_panel
from turns_branch import load


def moves(path, A, slack, seed):
    fn = ctypes.CDLL(str(path.resolve())).moves
    fn.argtypes = [ctypes.c_int] + [ctypes.c_void_p] * 6
    fn.restype = ctypes.c_int
    require(
        A.has_canonical_format
        and len(slack) == A.shape[0] < 2**31
        and A.shape[1] == 667
        and A.nnz < 2**31
        and A.data.dtype == np.int64
        and A.indices.dtype == A.indptr.dtype == np.int32,
        "extent",
    )
    mask = np.empty((667, 11), dtype=np.uint64)
    require(
        fn(
            len(slack),
            *[z.ctypes.data for z in (A.indptr, A.indices, A.data, slack, seed, mask)],
        ),
        "enumeration",
    )
    return np.unpackbits(
        mask.astype("<u8", copy=False).view(np.uint8), axis=1, bitorder="little"
    )[:, :667]


def run(a):
    old = roster(a.frozen)
    b, _d = load(a.prefix)
    p = Projection(b)
    A = p.bank.rows
    A.sum_duplicates()
    A.sort_indices()
    require(A.nnz < 2**31, "count")
    A.indices = A.indices.astype(np.int32)
    A.indptr = A.indptr.astype(np.int32)
    require(A.data.max() < 10**6 and A.data.min() >= 0, "weights")
    seed = decode(a.seed.read_bytes(), b"POINTS2")
    oldkeys = {r[:667].tobytes() for r in old}
    cursors = {}
    counts = []
    for q in seed:
        cost = q[:667]
        require(cost.sum() == 253, "budget")
        feasible = moves(a.so, A, A @ cost - p.bank.rhs, cost)
        np.fill_diagonal(feasible, 0)
        for i, j in np.argwhere(feasible):
            x = cost.copy()
            x[i] -= 1
            x[j] += 1
            if x.tobytes() not in oldkeys:
                cursors[x.tobytes()] = x
        counts.append(int(feasible.sum()))
    print("counts", counts, "fresh", len(cursors), flush=True)
    found = []
    if cursors:
        allrows = np.stack(list(cursors.values()))
        for k in range(0, len(allrows), 8):
            found.extend(p.lift(allrows[k : k + 8]))
        write_panel(a.out, np.stack(found))
    a.out.with_suffix(".info").write_bytes(
        encode({"counts": counts, "fresh": len(found)})
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("frozen", "prefix", "seed", "so", "out"):
        cli.add_argument(key, type=Path)
    run(cli.parse_args())
