"""Test whether zero-slack projections force inconsistent rooted triples on d10."""

import argparse
import ctypes
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from construct_records_bank import decode
from cursors_dual_reprice import clean_rows, pack
from turns_branch import load


def conflicts(lib, raw, packed):
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    packed = np.ascontiguousarray(packed, dtype=np.int32)
    require(raw.shape == (667, 298) and packed.shape == (len(packed), 65), "dimensions")
    stats = np.zeros(2, dtype=np.int64)
    out = np.zeros((298, 298), dtype=np.int32)
    P, I = ctypes.c_void_p, ctypes.c_int
    fn = ctypes.CDLL(str(lib.resolve())).check
    fn.argtypes = [P, P, I, P, P]
    fn.restype = I
    n = fn(
        raw.ctypes.data,
        packed.ctypes.data,
        len(packed),
        out.ctypes.data,
        stats.ctypes.data,
    )
    require(n == out.any(axis=1).sum(), "Aho differential")
    return out, stats


def run(a):
    t = monotonic()
    b, _d = load(a.prefix)
    raw = np.load(a.raw)["raw"]
    clean = clean_rows(b, 876707)
    pts = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.points])
    for i in a.indices:
        x = pts[i]
        tight = clean[b.rows[clean] @ x == b.rhs[clean]]
        extra = np.flatnonzero((x[:667] == 0) & (raw.max(axis=1) > 0))
        mat = pack(b.rows, tight)
        st = np.zeros((len(extra), 65), dtype=np.int32)
        st[:, 0] = 1
        st[:, 1] = extra
        print("start", i, len(mat), len(extra), round(monotonic() - t, 2), flush=True)
        out, stats = conflicts(a.lib, raw, np.vstack([mat, st]))
        counts = out.sum(axis=1)
        print(
            "conflicts",
            i,
            stats.tolist(),
            int(sum(counts > 0)),
            int(np.min(counts[counts > 0], initial=299)),
            round(monotonic() - t, 2),
            flush=True,
        )
        if out.any():
            np.savez(
                a.out.with_suffix(f".{i}.npz"), out=out, tight=tight, extra=extra, x=x
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["prefix", "raw", "lib", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("points", nargs="+", type=Path)
    cli.add_argument("--indices", nargs="+", type=int, default=[0])
    run(cli.parse_args())
