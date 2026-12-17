"""Look up tight partners for an admissible center over a fixed point."""

import argparse
import ctypes
import json
import time
from pathlib import Path

import numpy as np
from construct_records import require
from repairs_triple_data import Bank
from stitches_triple_fan import budget
from stitches_triple_label import label


def scan(a):
    t0 = time.process_time()
    b = Bank(a.base)
    q = budget(b, a.points)
    extent = 30720
    ranks = np.memmap(
        a.table, mode="r", dtype=np.uint8, shape=(extent * (extent - 1) // 2,)
    )
    ids = np.ascontiguousarray(b.groups, dtype=np.uint32)
    require(
        b.labels.flags.c_contiguous
        and b.labels.shape == (len(ids), 298)
        and b.labels.dtype == np.uint16
        and b.labels.max() < 298,
        "labels",
    )
    f = ctypes.CDLL(str(a.library.resolve())).scan
    ptr = ctypes.c_void_p
    u = ctypes.c_uint
    f.argtypes = [ptr, u, ptr, ptr, ptr, u, u, u, u, u, ptr, ptr]
    out = np.zeros((a.limit, 4), dtype=np.int32)
    union = np.zeros(q.shape[1], dtype=bool)
    picked = {}
    for k in range(min(q.shape[1], a.count)):
        if union[k]:
            continue
        obs = np.ascontiguousarray(q[:, k], dtype=np.int16)
        stats = np.zeros(3, dtype=np.uint64)
        n = f(
            b.labels.ctypes.data,
            len(ids),
            ids.ctypes.data,
            obs.ctypes.data,
            ranks.ctypes.data,
            extent,
            a.budget,
            a.arms,
            a.seed + k,
            a.limit,
            out.ctypes.data,
            stats.ctypes.data,
        )
        require(n >= 0, "native search")
        for i, j, z, r in out[:n].tolist():
            h = (
                (q[i] + q[j] + q[z] < 2)
                if r == 2
                else (3 * q[i] + 2 * q[j] + 2 * q[z] < 2 * r)
            )
            require(h[k], "separation")
            picked.setdefault(h.tobytes(), [[i, j, z], [1, r - 1]])
            union |= h
        print(
            k,
            stats.tolist(),
            n,
            "offer signatures",
            len(picked),
            "excluded",
            union.sum(),
            "cpu",
            round(time.process_time() - t0, 2),
            flush=True,
        )
        a.out.write_text(json.dumps(label(b, picked.values())))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("table", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("points", nargs="+", type=Path)
    cli.add_argument("--count", type=int, default=5)
    cli.add_argument("--arms", type=int, default=10)
    cli.add_argument("--limit", type=int, default=500)
    cli.add_argument("--budget", type=int, default=500000)
    cli.add_argument("--seed", type=int, default=87293)
    scan(cli.parse_args())
