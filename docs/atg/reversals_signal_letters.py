"""Cross-check forced paths by bitsets of indexed agreement forests."""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

import numpy as np

from repairs_signal import W, require
from reversals_signal_dp import read


def lookup(a, b):
    # For each tip, the length of its letter class at every site.
    def keys(s):
        return list(map(tuple, np.array([np.bincount(x)[x] for x in s]).T))

    labels = defaultdict(list)
    for j, key in enumerate(keys(a)):
        labels[key].append(j)
    ids = np.roll(np.arange(a.shape[1]), -1)
    if keys(a[:, ids]) != keys(b):
        ids = np.array([labels[k].pop() for k in keys(b)])
    require(len(set(ids)) == len(ids), "taxa")
    for x, y in zip(a[:, ids], b, strict=True):
        require(np.array_equal(x[:, None] == x, y[:, None] == y), "terminal encoding")
    return ids


def contacts(edges, groups, keep, universe):
    n = len(edges) + 1
    # Incoming support for each color along both directions.
    occupied = [0] * (2 * n)
    conflict = 0
    for blocks in groups.values():
        covered = [0] * (2 * n)
        for block in blocks:
            if len(block) < 2:
                continue
            inward = [0] * (2 * n)
            outward = [0] * (2 * n)
            for x in block:
                inward[x if x < n else 2 * n - 1] = universe
            for y, (a, b) in enumerate(edges, n):
                inward[y] = (inward[a] & keep[a]) | (inward[b] & keep[b])
            outward[2 * n - 2] = inward[2 * n - 1] & keep[2 * n - 1]
            for y in range(2 * n - 2, n - 1, -1):
                a, b = edges[y - n]
                for x, z in [(a, b), (b, a)]:
                    outward[x] = (outward[y] | (inward[z] & keep[z])) & keep[x]
                    covered[x] |= inward[x] & outward[x]
        for x, m in enumerate(covered):
            conflict |= m & occupied[x]
            occupied[x] |= m
    return conflict


def audit(root):
    folder = root / "signal"
    raw, edges, _ = read(folder / "d4.in")
    a = np.load(root.parent / W / "dual/base.npz")["raw"]
    r = np.array(raw).T
    ids = lookup(a[a.max(1) > 0], r)
    print("taxa", len(ids), len(np.unique(r.T, axis=0)))
    c = [[] for _ in range(3)]
    opened = {
        tuple(map(int, z.split()[1:]))
        for z in (folder / "d3.labels").read_text().splitlines()
        if z.startswith("open ")
    }
    for line in (folder / "d3.cuts.txt").read_text().splitlines():
        terms = tuple(map(int, line.split()))
        c[terms[0]].append(terms)
    for i, cuts in enumerate(c):
        universe = (1 << len(cuts)) - 1
        incident = np.zeros((len(ids) * 2 - 2, len(cuts)), dtype=np.uint8)
        opened_bits = 0
        for j, q in enumerate(cuts):
            for x in q[2:]:
                incident[x, j] = 1
            if q in opened:
                opened_bits |= 1 << j
        keep = [
            universe ^ int.from_bytes(v, "little")
            for v in np.packbits(incident, axis=1, bitorder="little")
        ]
        caps = np.load(root / "dual" / f"path{i}.npz")["caps"]
        for name in [f"path{i}", f"after{i}-500-2", f"prem{i}"]:
            p = np.load(root / "dual" / (name + ".npz"))["p"][:, ids]
            conflicts = 0
            active = []
            for j in np.flatnonzero(caps > 1):
                s = p[j]
                u = np.unique(s)
                n = len(u)
                if n == len(ids):
                    continue
                require(n >= caps[j], "too few groups")
                groups = defaultdict(list)
                for key in u:
                    block = np.flatnonzero(s == key)
                    letters = np.unique(a[j, ids[block]])
                    require(len(letters) == 1, "letter inconsistency")
                    groups[key if n == caps[j] else letters[0]].append(block)
                if contacts(edges, groups, [1] * len(keep), 1):
                    hit = contacts(edges, groups, keep, universe)
                    conflicts |= hit
                    active.append((int(j) + 1, hit.bit_count()))
            print(
                name,
                len(cuts),
                conflicts.bit_count(),
                opened_bits.bit_count(),
                (conflicts & opened_bits).bit_count(),
                active,
                flush=True,
            )


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    audit(cli.parse_args().archive.resolve())
