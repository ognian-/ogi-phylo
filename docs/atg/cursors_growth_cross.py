"""Upper screen over all tight pairs by crossing repeated minority classes."""

import argparse
import ctypes
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import Bank, decode
from cursors_dual_reprice import clean_rows, pack
from scipy import sparse


def crossing(pairs):
    hits = []
    different = 0
    for i, (a, u) in enumerate(pairs):
        for j in range(i):
            b, v = pairs[j]
            if not (a & b and a & ~b and b & ~a):
                continue
            different += 1
            if a & v and b & u:
                hits.append((i, j))
    return different, hits


def labels(raw, rows, lib):
    require(
        raw.shape == (667, 298)
        and raw.min() >= 0
        and raw.max() < 4
        and rows.shape[1] == 65,
        "d10 inputs",
    )
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    rows = np.ascontiguousarray(rows, dtype=np.int32)
    result = np.empty((12000, 10), np.uint64)
    fn = ctypes.CDLL(str(lib.resolve())).quotient
    P, I = ctypes.c_void_p, ctypes.c_int
    fn.argtypes = [P, P, I, I, P, P, P]
    fn.restype = I
    hits = np.zeros(1, np.uint64)
    corners = np.zeros((len(result), 4), np.int32)
    n = fn(
        raw.ctypes.data,
        rows.ctypes.data,
        len(rows),
        len(result),
        result.ctypes.data,
        hits.ctypes.data,
        corners.ctypes.data,
    )
    require(n >= 0, "quotient capacity or invalid symbols")
    require(hits[0] <= len(corners), "square list capped")
    print("square pairs", int(hits[0]), flush=True)
    return result[:n], corners[: int(hits[0])]


def main(a):
    d = np.load(a.start.with_suffix(".npz"))
    q = decode(a.point.read_bytes(), b"POINTS2")
    b = Bank(667, 375, sparse.load_npz(a.start.with_suffix(".csr.npz")), d["B"], {})
    require(b.verify(q).tolist() == [627], "witness must survive")
    raw = np.load(a.raw)["raw"]
    ids = clean_rows(b, a.extent)
    gap = b.rows @ q[0] - b.rhs
    choices = ids[gap[ids] < 1]
    result, corners = labels(raw, pack(b.rows, choices), a.lib)
    print(
        "full",
        len(b.rhs),
        "clean",
        len(ids),
        "tight",
        len(choices),
        "classes",
        len(result),
        flush=True,
    )
    np.savez(a.out, labels=result, rows=choices, corners=corners)
    require(len(result) <= 15000, "pairwise test too large")
    masks = [
        (
            int.from_bytes(r[:5].tobytes(), "little"),
            int.from_bytes(r[5:].tobytes(), "little"),
        )
        for r in result
    ]
    count, hits = crossing(masks)
    print("overlaps", count, "possible crossings", len(hits), hits[:8], flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("start", type=Path)
    cli.add_argument("point", type=Path)
    cli.add_argument("raw", type=Path)
    cli.add_argument("lib", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--extent", type=int, required=True)
    main(cli.parse_args())
