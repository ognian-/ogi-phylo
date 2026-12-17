"""Enumerate positive-pair wedges and price exact integer repair deficits."""

import argparse
import ctypes
import json
import time
from collections import Counter
from pathlib import Path

import numpy as np
from construct_records import require
from repairs_triple_data import Bank


def projector(path, labels):
    f = ctypes.CDLL(str(path.resolve())).batch
    f.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint,
        ctypes.c_void_p,
        ctypes.c_uint,
        ctypes.c_void_p,
    ]
    require(
        labels.flags.c_contiguous
        and labels.dtype == np.uint16
        and labels.shape[1] == 298
        and labels.max() < 298,
        "labels",
    )

    def rank(queries):
        queries = np.ascontiguousarray(queries, dtype=np.uint32)
        out = np.zeros(len(queries), dtype=np.uint16)
        require(
            queries.ndim == 2
            and queries.shape[1] == 3
            and f(
                labels.ctypes.data,
                len(labels),
                queries.ctypes.data,
                len(queries),
                out.ctypes.data,
            )
            == 0
            and out.max(initial=0) < 298,
            "rank computation",
        )
        return out.astype(np.int32)

    return rank


def bits(rows):
    return [
        int.from_bytes(row, "little")
        for row in np.packbits(rows, axis=1, bitorder="little")
    ]


def scan(args):
    t0 = time.process_time()
    b = Bank(args.base)
    rank = projector(args.library, b.labels)
    adj = [{} for _ in b.sites]
    for i, j, r in b.edges:
        i, j, r = int(i), int(j), int(r)
        adj[i][j] = adj[j][i] = r
    used = {tuple(map(int, row[:3])) for row in b.triples}
    q = b.q.astype(np.int16)
    print(
        "q",
        q.shape,
        "n",
        len(adj),
        "max degree",
        max(map(len, adj)),
        "pairs",
        len(b.edges),
        "max rank",
        b.edges[:, 2].max(),
        flush=True,
    )
    stats = Counter()
    seq = []
    hits = {}
    masks = {}
    pool = {}
    cover = 0

    def flush():
        nonlocal cover
        if not seq:
            return
        z = np.asarray(seq, np.uint32)
        seq.clear()
        ranks = rank(z)
        stats["queries"] += len(z)
        r1 = np.fromiter((adj[i][j] for i, j, k in z), dtype=np.int32)
        r2 = np.fromiter((adj[i][k] for i, j, k in z), dtype=np.int32)
        pick = ranks > np.maximum(r1, r2)
        stats["promising"] += int(pick.sum())
        z = z[pick]
        if len(z):
            third = rank(z[:, [1, 2, 2]])
            for (i, j, k), r, p, v, w in zip(
                z.tolist(),
                ranks[pick].tolist(),
                r1[pick].tolist(),
                r2[pick].tolist(),
                third.tolist(),
                strict=True,
            ):
                key = tuple(sorted((i, j, k)))
                if key in used or r <= max(w, (p + v + w + 1) // 2):
                    continue
                if len(pool) < args.pool:
                    pool[key] = r
                miss = q[i] + q[j] + q[k] < r
                if not miss.any():
                    continue
                mask = bits(miss[None, :])[0]
                hits[key] = r
                cover |= mask
                if mask not in masks:
                    masks[mask] = key
        if (
            stats["queries"] // 500000 != (stats["queries"] - len(pick)) // 500000
            or stats["queries"] < 150000
        ):
            print(
                "priced",
                stats,
                "hits",
                len(hits),
                "patterns",
                len(masks),
                "cover",
                cover.bit_count(),
                "cpu",
                round(time.process_time() - t0, 2),
                flush=True,
            )

    for i in sorted(range(len(adj)), key=lambda t: (len(adj[t]), t)):
        row = adj[i]
        if len(row) < 2:
            continue
        neigh = list(row)
        rr = np.array(list(row.values()), np.int16)
        if args.mode == "tight":
            flags = bits((q[neigh] == 0) & (q[i] == rr[:, None]))
            good = [(j, f) for j, f in zip(neigh, flags, strict=True) if f]
            for u, (j, m) in enumerate(good):
                for k, n in good[:u]:
                    if m & n:
                        seq.append((i, j, k))
                if len(seq) >= 90000:
                    flush()
        elif args.mode == "overlap":
            debts = rr[:, None] - q[neigh]
            cap = q[i] - debts
            for z in range(int(rr.max())):
                left = bits(cap == z)
                right = bits(debts > z)
                lr = [(j, f) for j, f in zip(neigh, left, strict=True) if f]
                rl = [(j, f) for j, f in zip(neigh, right, strict=True) if f]
                for j, m in lr:
                    for k, n in rl:
                        if j < k and m & n:
                            seq.append((i, j, k))
                    if len(seq) >= 90000:
                        flush()
        else:
            for u, j in enumerate(neigh):
                for k in neigh[:u]:
                    seq.append((i, j, k))
                if len(seq) >= 90000:
                    flush()
        if stats["queries"] >= args.budget:
            break
    flush()
    print(
        "final",
        stats,
        "hits",
        len(hits),
        "patterns",
        len(masks),
        "cover",
        cover.bit_count(),
        "cpu",
        round(time.process_time() - t0, 2),
        flush=True,
    )
    for suffix, data in [
        (".json", hits),
        (".pool", pool),
        (".mini", {k: hits[k] for k in masks.values()}),
    ]:
        rows = [b.offer(k, r) for k, r in data.items()]
        args.out.with_suffix(suffix).write_text(json.dumps(rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--mode", choices=["tight", "overlap", "full"], default="tight")
    cli.add_argument("--budget", type=int, default=200000000)
    cli.add_argument("--pool", type=int, default=12000)
    scan(cli.parse_args())
