"""Look for path packings forced by tight-projection quartets."""

import argparse
import json
from itertools import combinations
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from construct_records_bank import decode
from cursors_dual_reprice import clean_rows
from turns_branch import load


def support_masks(raw, keys):
    tags = np.zeros((len(keys), len(raw[0])), dtype=np.uint64)
    require(
        max(map(len, keys)) <= 32 and raw.min() >= 0 and raw.max() <= 3,
        "packed alphabet",
    )
    for j, key in enumerate(keys):
        q = np.array(raw[list(key)], dtype=np.uint64)
        tags[j] = (q << (2 * np.arange(len(q), dtype=np.uint64))[:, None]).sum(axis=0)
    tags = tags.T.copy()
    return [
        [
            int.from_bytes(t, "little")
            for t in np.packbits(tags == line, axis=1, bitorder="little")
        ]
        for line in tags
    ]


def forces(masks, p, q):
    a, b = p
    c, d = q
    return masks[a][b] & masks[c][d] & ~masks[a][c]


def witness(masks, paths, need, cap):
    adj = [0 for _ in paths]
    for i, j in combinations(range(len(paths)), 2):
        if forces(masks, paths[i], paths[j]):
            adj[i] |= 1 << j
            adj[j] |= 1 << i
    visited = 0

    def search(vertices, rest):
        nonlocal visited
        if rest == 0:
            return []
        if visited >= cap:
            return None
        visited += 1
        while vertices.bit_count() >= rest:
            pick = vertices & -vertices
            v = pick.bit_length() - 1
            vertices ^= pick
            if (adj[v] & vertices).bit_count() < rest - 1:
                continue
            children = search(vertices & adj[v], rest - 1)
            if children is not None:
                return [paths[v], *children]
        return None

    return search((1 << len(paths)) - 1, need), visited


def probe(raw, keys, x, limit, cap):
    masks = support_masks(raw, keys)
    L, R = np.triu_indices(len(raw[0]), 1)
    distance = (raw[:, L] != raw[:, R]).sum(axis=0)
    order = np.argsort(distance, kind="stable")
    L, R = L[order], R[order]
    out = []
    caps = tests = 0
    for site in np.flatnonzero(x[: len(raw)] > 0):
        rate = len(set(raw[site])) - 1 + int(x[site])
        eligible = np.flatnonzero(raw[site, L] != raw[site, R])
        pool = []
        for j in eligible:
            a, b = int(L[j]), int(R[j])
            if masks[a][b]:
                pool.append((a, b))
                if len(pool) == limit:
                    break
        win, n = witness(masks, pool, rate + 1, cap)
        tests += 1
        caps += int(n >= cap)
        if win:
            claims = []
            for p, q in combinations(win, 2):
                links = forces(masks, p, q)
                k = (links & -links).bit_length() - 1
                claims.append([p, q, k])
            out.append([int(site), rate, win, claims])
    return out, tests, caps


def run(a):
    t = monotonic()
    b, _d = load(a.prefix)
    raw = np.load(a.raw)["raw"]
    clean = clean_rows(b, 876707)
    pts = decode(a.points.read_bytes(), b"POINTS2")
    for i in a.indices:
        x = pts[i]
        tight = clean[b.rows[clean] @ x == b.rhs[clean]]
        extra = np.flatnonzero((x[:667] == 0) & (raw.max(axis=1) > 0))
        rng = np.random.default_rng(a.seed)
        tight = tight[
            rng.choice(len(tight), size=min(len(tight), a.rows), replace=False)
        ]
        keys = [(int(j),) for j in extra] + [
            tuple(map(int, b.rows[j].indices)) for j in tight
        ]
        out, tests, caps = probe(raw, keys, x, a.paths, a.work)
        print(
            "paths",
            i,
            len(keys),
            tests,
            caps,
            len(out),
            [u for u, *_ in out],
            round(monotonic() - t, 2),
            flush=True,
        )
        a.out.with_suffix(f".{i}.json").write_text(
            json.dumps(
                {
                    "prefix": str(a.prefix),
                    "rows": tight.tolist(),
                    "extra": extra.tolist(),
                    "hits": out,
                    "caps": caps,
                    "tests": tests,
                }
            )
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["prefix", "raw", "points", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--indices", nargs="+", type=int, default=[0])
    cli.add_argument("--seed", type=int, default=10)
    cli.add_argument("--paths", type=int, default=96)
    cli.add_argument("--work", type=int, default=30000)
    cli.add_argument("--rows", type=int, default=4096)
    run(cli.parse_args())
