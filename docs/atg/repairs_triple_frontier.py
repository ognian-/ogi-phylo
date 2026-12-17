"""Reprice pairs exactly within a partition prefix, then test sampled disjoint cores."""

import argparse
import json
import time
from collections import Counter
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import decode
from repairs_triple_core import cores
from repairs_triple_data import Bank
from repairs_triple_scan import bits
from scipy import sparse


def run(a):
    t0 = time.process_time()
    b = Bank(a.base)
    p = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.points])
    n = min(int(b.groups.max()) + 1, a.prefix)
    m = np.memmap(a.table, dtype=np.uint8, mode="r", shape=(n * (n - 1) // 2,))
    ids = np.argsort(b.groups, kind="stable")
    ids = ids[b.groups[ids] < n]
    names = b.groups[ids].astype(np.int64)
    first = np.searchsorted(names, np.arange(n + 1))
    col = np.array([v for s in b.sites for v in s], dtype=np.int32)
    A = sparse.csr_matrix(
        (np.ones(len(col), np.int32), col, np.cumsum([0] + list(map(len, b.sites)))),
        shape=(len(b.sites), 667),
    )
    q = A @ p[:, :667].T.astype(np.int32) - b.b[:, None]
    require(q.min() >= 0 and q.max() < 128, "projection")
    uq, inv = np.unique(q.astype(np.int16), axis=0, return_inverse=True)
    inv = inv.ravel()
    cheap = np.empty((len(uq), len(uq)), np.int16)
    zero = np.empty((len(uq), len(uq)), bool)
    for i, qi in enumerate(uq):
        cheap[i] = (uq + qi).min(axis=1)
        zero[i] = ((qi == 1) & (uq == 0)).any(axis=1)
    print("sites", n, "profiles", len(uq), "points", len(p), flush=True)
    e = np.full((n, n), 0, np.uint8)
    for j in range(1, n):
        e[j, :j] = m[j * (j - 1) // 2 : j * (j + 1) // 2]
    # Keep one representative for each distinct set of excluded assignments.
    act = inv[ids]
    direct = {}
    batch = []
    cover = 0
    zero_mask = bits(q == 0)
    one_mask = bits(q == 1)
    rng = np.random.default_rng(a.seed)
    for start in range(0, n if not a.mixed else 0, 512):
        end = min(start + 512, n)
        for t in range(first[start], first[end]):
            i = ids[t]
            g = names[t]
            k = first[g]
            if not k:
                continue
            u = e[g, names[:k]]
            short = np.flatnonzero(u > cheap[inv[i], act[:k]])
            if len(short):
                for v in short:
                    j = ids[v]
                    r = int(u[v])
                    h = bits((q[i] + q[j] < r)[None, :])[0]
                    if h and h not in direct:
                        direct[h] = b.offer([i, j], r)
                    cover |= h
        if start % 8192 == 0:
            print(
                "pairs",
                start,
                len(direct),
                cover.bit_count(),
                time.process_time() - t0,
                flush=True,
            )
    print(
        "direct skipped" if a.mixed else "direct",
        len(direct),
        cover.bit_count(),
        "first",
        bool(cover & 1),
        "time",
        time.process_time() - t0,
        flush=True,
    )
    a.out.with_suffix(".pairs").write_text(json.dumps(list(direct.values())))
    if not a.arms:
        return
    stats = Counter()
    pool = [{} for s in b.sites]
    for start in range(0, n, 512):
        end = min(start + 512, n)
        for g in range(start, end):
            e[g, g:] = e[g:, g]
            for i in ids[first[g] : first[g + 1]]:
                if a.mixed:
                    if not np.any(q[i]):
                        continue
                    capacity = e[g, names]
                    for debit in range(1, int(capacity.max()) + 1):
                        possible = (uq <= debit - 1).any(axis=1)
                        arms = ids[(capacity == debit) & possible[act]]
                        if not len(arms):
                            continue
                        stats["potential"] += len(arms)
                        if len(arms) > a.arms:
                            arms = rng.choice(arms, size=a.arms, replace=False)
                        batch.extend((int(i), int(j), debit) for j in arms)
                else:
                    if not one_mask[i]:
                        continue
                    arms = ids[(e[g, names] == 1) & zero[inv[i], act]]
                    if len(arms) < 2:
                        continue
                    stats["potential"] += len(arms)
                    if len(arms) > a.arms:
                        arms = rng.choice(arms, size=a.arms, replace=False)
                    batch.extend((int(i), int(j), 1) for j in arms)
        if len(batch) >= 50000 or (end == n and batch):
            stats["sample"] += len(batch)
            witness = cores(a.cycle, b.labels, np.array(batch, np.int32)[:, :2])
            for (i, j, r), (c, d) in zip(batch, witness, strict=True):
                key = int.from_bytes(c, "little")
                if not key:
                    continue
                if a.mixed:
                    pool[i].setdefault(key, {})[(r, int(inv[j]))] = j
                    continue
                flags, owner = pool[i].setdefault(key, [0, {}])
                mask = one_mask[i] & zero_mask[j]
                if mask & ~flags:
                    owner[mask] = j
                    pool[i][key][0] |= mask
            batch.clear()
    fresh = 0
    hits = {}
    for i, groups in enumerate(pool):
        if a.mixed:
            for x, owners in groups.items():
                for y, others in groups.items():
                    if x >= y or x & y:
                        continue
                    for (r, idx), j in owners.items():
                        for (v, idy), k in others.items():
                            miss = q[i] + q[j] + q[k] < r + v
                            if not miss.any():
                                continue
                            key = bits(miss[None, :])[0]
                            if key not in hits:
                                hits[key] = b.offer([i, j, k], r + v)
                                fresh |= key
            continue
        for x, (f, owners) in groups.items():
            for y, (h, others) in groups.items():
                if x >= y or x & y or not f & h:
                    continue
                for m1, j in owners.items():
                    for m2, k in others.items():
                        key = m1 & m2
                        if key and key not in hits:
                            hits[key] = b.offer([i, j, k], 2)
                            fresh |= key
    a.out.with_suffix(".json").write_text(json.dumps(list(hits.values())))
    print(
        "center",
        stats,
        len(hits),
        fresh.bit_count(),
        "new",
        (fresh & ~cover).bit_count(),
        "combined",
        (cover | fresh).bit_count(),
        "first",
        bool(fresh & 1),
        "time",
        time.process_time() - t0,
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("table", type=Path)
    cli.add_argument("cycle", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("points", type=Path, nargs="+")
    cli.add_argument("--prefix", type=int, default=100000)
    cli.add_argument("--arms", type=int, default=32)
    cli.add_argument("--mixed", action="store_true")
    cli.add_argument("--seed", type=int, default=443)
    run(cli.parse_args())
