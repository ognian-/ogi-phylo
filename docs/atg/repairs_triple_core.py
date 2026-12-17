"""Find charged centers with incompatible marginal cycle witnesses."""

import argparse
import ctypes
import json
import time
from collections import Counter
from pathlib import Path

import numpy as np
from construct_records import require
from repairs_triple_data import Bank
from repairs_triple_scan import bits, projector


def cores(path, labels, edges):
    f = ctypes.CDLL(str(path.resolve())).cycles
    f.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint,
        ctypes.c_void_p,
        ctypes.c_uint,
        ctypes.c_void_p,
    ]
    ij = np.ascontiguousarray(edges, dtype=np.uint32)
    result = np.zeros((len(ij), 2, 40), np.uint8)
    require(
        f(labels.ctypes.data, len(labels), ij.ctypes.data, len(ij), result.ctypes.data)
        == 0,
        "cycle extraction",
    )
    return result


def main(args):
    t0 = time.process_time()
    b = Bank(args.base)
    edges = b.edges[b.edges[:, 2] == 1, :2]
    witnesses = cores(args.cycle, b.labels, edges)
    rank = projector(args.library, b.labels)
    print("cycles", len(edges), flush=True)
    zeros = bits(b.q == 0)
    ones = bits(b.q == 1)
    pool = [{} for s in b.sites]
    for (i, j), (c, d) in zip(edges.tolist(), witnesses, strict=True):
        if not c.any():
            continue
        for x, y, z in [(i, j, c), (j, i, d)]:
            if not (ones[x] & zeros[y]):
                continue
            core = int.from_bytes(z, "little")
            require(core.bit_count() >= 2, "cycle core")
            flags, owner = pool[x].setdefault(core, [0, {}])
            mask = ones[x] & zeros[y]
            if mask & ~flags:
                owner[mask] = y
                pool[x][core][0] |= mask
    hits = {}
    stats = Counter()
    for i, groups in enumerate(pool):
        for x, (a, ta) in groups.items():
            for y, (b1, tb) in groups.items():
                if x >= y or not a & b1:
                    continue
                stats["paired"] += 1
                if x & y:
                    continue
                stats["disjoint"] += 1
                for m, j in ta.items():
                    for n, k in tb.items():
                        h = m & n
                        if h:
                            hits[(i, j, k)] = h
    print(
        "distinct core groups",
        sum(map(len, pool)),
        "max",
        max(map(len, pool)),
        stats,
        "rows",
        len(hits),
        flush=True,
    )
    cover = 0
    novel = 0
    if hits:
        z = np.array(list(hits), np.uint32)
        r = rank(z)
        rb = rank(z[:, [1, 2, 2]])
        print("ranks", Counter(zip(r, rb)), flush=True)
        for mask, v, w in zip(hits.values(), r, rb, strict=True):
            cover |= mask
            if v < 2 and w == 0:
                novel |= mask
        args.out.with_suffix(".json").write_text(
            json.dumps([b.offer(k, 2) for k in hits])
        )
    print(
        "covers",
        cover.bit_count(),
        "novel",
        novel.bit_count(),
        "cpu",
        time.process_time() - t0,
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("cycle", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("out", type=Path)
    main(cli.parse_args())
